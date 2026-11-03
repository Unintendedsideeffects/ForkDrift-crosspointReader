#include "network/ota/SerialOtaSession.h"

#include <mbedtls/base64.h>

#include <cstdio>
#include <cstring>

#include "Memory.h"

void SerialOtaSession::abortSession(const OtaFlashOps& ops) {
  if (inProgress_) {
    ops.abort(ops.ctx);
    inProgress_ = false;
  }
  decodeBuffer_.reset();
}

void SerialOtaSession::emitError(SerialOtaReplyFn emitReply, void* replyCtx, const char* reason) {
  char line[64];
  snprintf(line, sizeof(line), "OTA_ERR:%s\n", reason);
  emitReply(replyCtx, line);
}

SerialOtaHandleResult SerialOtaSession::handleCommand(const String& cmd, const OtaFlashOps& ops,
                                                      const unsigned long nowMs, SerialOtaReplyFn emitReply,
                                                      void* replyCtx) {
  if (cmd == "OTA_BEGIN") {
    lastActivityMs_ = nowMs;
    abortSession(ops);
    decodeBuffer_ = makeUniqueNoThrow<uint8_t[]>(kDecodeBufferSize);
    if (!decodeBuffer_) {
      emitError(emitReply, replyCtx, "out of memory");
      return {true, false};
    }
    if (!ops.begin(ops.ctx)) {
      decodeBuffer_.reset();
      emitError(emitReply, replyCtx, otaFlashOpsState(ops.ctx)->lastError);
      return {true, false};
    }
    inProgress_ = true;
    emitReply(replyCtx, "OTA_OK\n");
    return {true, false};
  }

  if (cmd.startsWith("OTA_DATA:")) {
    lastActivityMs_ = nowMs;
    if (!inProgress_ || !decodeBuffer_) {
      emitError(emitReply, replyCtx, "not started");
      return {true, false};
    }
    const char* b64 = cmd.c_str() + 9;
    size_t outLen = 0;
    const int rc = mbedtls_base64_decode(decodeBuffer_.get(), kDecodeBufferSize, &outLen,
                                         reinterpret_cast<const uint8_t*>(b64), strlen(b64));
    if (rc != 0) {
      abortSession(ops);
      emitError(emitReply, replyCtx, "base64");
      return {true, false};
    }
    if (!ops.write(ops.ctx, decodeBuffer_.get(), outLen)) {
      abortSession(ops);
      emitError(emitReply, replyCtx, otaFlashOpsState(ops.ctx)->lastError);
      return {true, false};
    }
    emitReply(replyCtx, "OTA_OK\n");
    return {true, false};
  }

  if (cmd == "OTA_END") {
    lastActivityMs_ = nowMs;
    if (!inProgress_) {
      decodeBuffer_.reset();
      emitError(emitReply, replyCtx, "not started");
      return {true, false};
    }
    inProgress_ = false;
    decodeBuffer_.reset();
    if (!ops.end(ops.ctx)) {
      emitError(emitReply, replyCtx, otaFlashOpsState(ops.ctx)->lastError);
      return {true, false};
    }
    emitReply(replyCtx, "OTA_OK\n");
    return {true, true};
  }

  if (cmd == "OTA_ABORT") {
    lastActivityMs_ = nowMs;
    abortSession(ops);
    emitReply(replyCtx, "OTA_OK\n");
    return {true, false};
  }

  return {false, false};
}

bool SerialOtaSession::checkIdleTimeout(const OtaFlashOps& ops, const unsigned long nowMs) {
  if (!inProgress_) {
    return false;
  }
  if (nowMs - lastActivityMs_ <= kIdleTimeoutMs) {
    return false;
  }
  abortSession(ops);
  return true;
}
