#include "KOReaderPendingProgress.h"

#include <ArduinoJson.h>
#include <HalStorage.h>
#include <Logging.h>

#include <mutex>

#include "KOReaderCredentialStore.h"

namespace kosync_pending {
namespace {

constexpr char PENDING_FILE[] = "/.crosspoint/kosync_pending.json";

// Guards the load-modify-save cycles; HalStorage serialises single calls only.
std::mutex queueMutex;

std::vector<KOReaderPendingProgress> loadUnlocked() {
  std::vector<KOReaderPendingProgress> records;
  if (!Storage.exists(PENDING_FILE)) {
    return records;
  }
  const String json = Storage.readFile(PENDING_FILE);
  JsonDocument doc;
  if (deserializeJson(doc, json.c_str()) || !doc.is<JsonArrayConst>()) {
    LOG_ERR("KOSync", "Unreadable pending progress file; starting empty");
    return records;
  }
  const JsonArrayConst array = doc.as<JsonArrayConst>();
  records.reserve(array.size() < kMaxRecords ? array.size() : kMaxRecords);
  for (JsonObjectConst entry : array) {
    KOReaderPendingProgress record;
    record.document = entry["document"] | std::string("");
    record.xpath = entry["xpath"] | std::string("");
    record.percentage = entry["percentage"] | 0.f;
    if (!record.document.empty() && !record.xpath.empty()) {
      upsert(records, std::move(record));
    }
  }
  return records;
}

bool saveUnlocked(const std::vector<KOReaderPendingProgress>& records) {
  if (records.empty()) {
    return !Storage.exists(PENDING_FILE) || Storage.remove(PENDING_FILE);
  }
  JsonDocument doc;
  JsonArray array = doc.to<JsonArray>();
  for (const auto& record : records) {
    JsonObject entry = array.add<JsonObject>();
    entry["document"] = record.document;
    entry["xpath"] = record.xpath;
    entry["percentage"] = record.percentage;
  }
  String json;
  serializeJson(doc, json);
  Storage.mkdir("/.crosspoint");
  return Storage.writeFile(PENDING_FILE, json);
}

}  // namespace

bool queue(KOReaderPendingProgress record) {
  if (record.document.empty() || record.xpath.empty()) {
    return false;
  }
  std::lock_guard<std::mutex> lock(queueMutex);
  auto records = loadUnlocked();
  LOG_INF("KOSync", "Queued progress %.1f%% for the next network session", record.percentage * 100);
  upsert(records, std::move(record));
  return saveUnlocked(records);
}

bool hasPending() {
  std::lock_guard<std::mutex> lock(queueMutex);
  return Storage.exists(PENDING_FILE);
}

size_t pushAll() {
  std::vector<KOReaderPendingProgress> snapshot;
  {
    std::lock_guard<std::mutex> lock(queueMutex);
    snapshot = loadUnlocked();
  }
  if (snapshot.empty() || !KOREADER_STORE.hasCredentials()) {
    return 0;
  }

  size_t pushed = 0;
  for (const auto& record : snapshot) {
    KOReaderProgress progress;
    progress.document = record.document;
    progress.progress = record.xpath;
    progress.percentage = record.percentage;
    const auto result = KOReaderSyncClient::updateProgress(progress);
    const PushOutcome outcome = classifyPush(result, KOReaderSyncClient::lastHttpCode);

    if (outcome == PushOutcome::Pushed || outcome == PushOutcome::Rejected) {
      if (outcome == PushOutcome::Pushed) {
        ++pushed;
      } else {
        LOG_ERR("KOSync", "Server refused queued progress (HTTP %d); dropping it", KOReaderSyncClient::lastHttpCode);
      }
      std::lock_guard<std::mutex> lock(queueMutex);
      auto records = loadUnlocked();
      removePushed(records, record);
      saveUnlocked(records);
      continue;
    }
    LOG_ERR("KOSync", "Progress push failed: %s", KOReaderSyncClient::errorString(result));
    if (outcome == PushOutcome::KeepStop) {
      break;
    }
  }
  LOG_INF("KOSync", "Pushed %u of %u queued positions", static_cast<unsigned>(pushed),
          static_cast<unsigned>(snapshot.size()));
  return pushed;
}

}  // namespace kosync_pending
