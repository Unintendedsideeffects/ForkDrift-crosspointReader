#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "KOReaderSyncClient.h"

/**
 * Reading position recorded when a book closes, pushed to the KOSync server by
 * the next network session. The reader never holds the radio, so the push
 * cannot happen at close time; the record waits on SD in between.
 */
struct KOReaderPendingProgress {
  std::string document;  // KOSync document hash (filename or partial-MD5, per match method)
  std::string xpath;     // KOReader-style position
  float percentage = 0.f;
};

namespace kosync_pending {

// One record per book; a reader rarely has more than a few unsynced books.
constexpr size_t kMaxRecords = 8;

// Newest position for a document replaces the older one; past the cap the
// oldest record goes. Records are kept oldest-first.
inline void upsert(std::vector<KOReaderPendingProgress>& records, KOReaderPendingProgress record) {
  const auto existing = std::find_if(records.begin(), records.end(), [&record](const KOReaderPendingProgress& r) {
    return r.document == record.document;
  });
  if (existing != records.end()) {
    records.erase(existing);
  }
  records.push_back(std::move(record));
  while (records.size() > kMaxRecords) {
    records.erase(records.begin());
  }
}

// Drops `pushed` once the server has it, unless the book was closed again at a
// different position while the push was in flight (that newer record stays).
inline void removePushed(std::vector<KOReaderPendingProgress>& records, const KOReaderPendingProgress& pushed) {
  const auto match = std::find_if(records.begin(), records.end(), [&pushed](const KOReaderPendingProgress& r) {
    return r.document == pushed.document && r.xpath == pushed.xpath;
  });
  if (match != records.end()) {
    records.erase(match);
  }
}

enum class PushOutcome {
  Pushed,       // server has it: remove the record
  Rejected,     // server refused this record for good (4xx): remove it, try the next
  KeepTryNext,  // transient for this record (5xx): keep it, try the next
  KeepStop,     // nothing else will succeed this session (auth, network, heap): keep all, stop
};

inline PushOutcome classifyPush(const KOReaderSyncClient::Error error, const int httpCode) {
  switch (error) {
    case KOReaderSyncClient::OK:
      return PushOutcome::Pushed;
    case KOReaderSyncClient::SERVER_ERROR:
      return (httpCode >= 400 && httpCode < 500) ? PushOutcome::Rejected : PushOutcome::KeepTryNext;
    case KOReaderSyncClient::NO_CREDENTIALS:
    case KOReaderSyncClient::NETWORK_ERROR:
    case KOReaderSyncClient::AUTH_FAILED:
    case KOReaderSyncClient::LOW_MEMORY:
      return PushOutcome::KeepStop;
    default:
      return PushOutcome::KeepTryNext;
  }
}

// A failed push is not retried for a minute. The USB server re-asks its
// network-ready hooks on every start attempt, and an immediate retry kept
// deferring it, so it never came up (2026-10-27).
constexpr unsigned long kRetryGapMs = 60UL * 1000UL;

inline bool attemptDue(const bool attempted, const unsigned long nowMs, const unsigned long lastAttemptMs) {
  return !attempted || nowMs - lastAttemptMs >= kRetryGapMs;
}

// SD queue (/.crosspoint/kosync_pending.json). All three are safe to call from
// different tasks: the reader queues on the main loop while a session pushes
// on its own task.
bool queue(KOReaderPendingProgress record);
bool hasPending();
// Pushes every queued record over the current STA connection. Blocking; run it
// on a network task, never the main loop. Returns how many the server took.
size_t pushAll();

}  // namespace kosync_pending
