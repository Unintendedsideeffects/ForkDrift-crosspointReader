#include "features/koreader_sync/Registration.h"

#include <FeatureFlags.h>
#include <GfxRenderer.h>
#include <HeapGuard.h>
#include <HttpHeader.h>
#include <Logging.h>

#include <atomic>
#include <cstring>
#include <string>

#include "KOReaderCredentialStore.h"
#include "KOReaderPendingProgress.h"
#include "activities/settings/KOReaderSettingsActivity.h"
#include "core/features/FeatureCatalog.h"
#include "core/registries/LifecycleRegistry.h"
#include "core/registries/SettingsActionRegistry.h"
#include "core/registries/SyncServiceRegistry.h"
#include "network/background/BackgroundWifiService.h"

namespace features::koreader_sync {
namespace {

void copyToBuffer(const std::string& value, char* outBuf, const size_t bufSize) {
  if (outBuf == nullptr || bufSize == 0) {
    return;
  }

  std::strncpy(outBuf, value.c_str(), bufSize - 1);
  outBuf[bufSize - 1] = '\0';
}

void onSettingsLoaded(GfxRenderer& renderer) {
  (void)renderer;
  KOREADER_STORE.loadFromFile();
}

bool hasCredentials() { return KOREADER_STORE.hasCredentials(); }

// Progress queued at book close goes out with the next network session, before
// the web server takes its heap. On bgwifi the push runs on that task; the USB
// server is driven from the main loop, so there it gets a short-lived task and
// holds the server down until the push finishes (or the cap passes).
// 4 KB overflowed in the HTTPS handshake on device (2026-10-27, Grimmory over TLS);
// 8 KB matches the Terminus fetch task and bgwifi, which run the same client stack.
constexpr uint32_t PUSH_TASK_STACK = 8192;
constexpr uint32_t PUSH_TASK_OVERHEAD = 1024;
constexpr uint32_t PUSH_WAIT_CAP_MS = 15000;
std::atomic<bool> pushTaskRunning{false};
unsigned long pushDeferDeadlineMs = 0;
bool pushAttempted = false;
unsigned long lastPushAttemptMs = 0;

void pushTask(void*) {
  kosync_pending::pushAll();
  pushTaskRunning = false;
  vTaskDelete(nullptr);
}

void onBackgroundNetworkReady() {
  if (pushTaskRunning || !KOREADER_STORE.hasCredentials() ||
      !kosync_pending::attemptDue(pushAttempted, millis(), lastPushAttemptMs) || !kosync_pending::hasPending()) {
    return;
  }
  pushAttempted = true;
  lastPushAttemptMs = millis();
  if (BG_WIFI.isRunning()) {
    LOG_INF("KOSync", "Network ready; pushing queued progress before server startup");
    kosync_pending::pushAll();
    return;
  }
  if (!heapguard::canAllocate(PUSH_TASK_STACK + PUSH_TASK_OVERHEAD)) {
    LOG_INF("KOSync", "Deferring progress push: no room for the task stack (largest=%zu)", heapguard::largestBlock());
    return;
  }
  pushTaskRunning = true;
  if (xTaskCreate(&pushTask, "KOSyncPush", PUSH_TASK_STACK, nullptr, 1, nullptr) != pdPASS) {
    pushTaskRunning = false;
    LOG_ERR("KOSync", "Failed to create progress push task");
    return;
  }
  pushDeferDeadlineMs = millis() + PUSH_WAIT_CAP_MS;
}

bool backgroundStartupDeferred() {
  if (!pushTaskRunning) {
    return false;
  }
  if (static_cast<int32_t>(millis() - pushDeferDeadlineMs) >= 0) {
    LOG_ERR("KOSync", "Progress push still running past %u ms; starting server anyway",
            static_cast<unsigned>(PUSH_WAIT_CAP_MS));
    return false;
  }
  return true;
}

void getUsername(char* outBuf, size_t bufSize) { copyToBuffer(KOREADER_STORE.getUsername(), outBuf, bufSize); }

void getPassword(char* outBuf, size_t bufSize) { copyToBuffer(KOREADER_STORE.getPassword(), outBuf, bufSize); }

void getServerUrl(char* outBuf, size_t bufSize) { copyToBuffer(KOREADER_STORE.getServerUrl(), outBuf, bufSize); }

uint8_t getMatchMethod() { return static_cast<uint8_t>(KOREADER_STORE.getMatchMethod()); }

void setUsername(const char* value, const bool save) {
  KOREADER_STORE.setCredentials(value != nullptr ? value : "", KOREADER_STORE.getPassword());
  if (save && !KOREADER_STORE.saveToFile()) {
    LOG_WRN("KRS", "Failed to persist KOReader username");
  }
}

void setPassword(const char* value, const bool save) {
  KOREADER_STORE.setCredentials(KOREADER_STORE.getUsername(), value != nullptr ? value : "");
  if (save && !KOREADER_STORE.saveToFile()) {
    LOG_WRN("KRS", "Failed to persist KOReader password");
  }
}

void setServerUrl(const char* value, const bool save) {
  KOREADER_STORE.setServerUrl(value != nullptr ? value : "");
  if (save && !KOREADER_STORE.saveToFile()) {
    LOG_WRN("KRS", "Failed to persist KOReader server URL");
  }
}

void setMatchMethod(const uint8_t method, const bool save) {
  const auto selectedMethod = method == static_cast<uint8_t>(DocumentMatchMethod::BINARY)
                                  ? DocumentMatchMethod::BINARY
                                  : DocumentMatchMethod::FILENAME;
  KOREADER_STORE.setMatchMethod(selectedMethod);
  if (save && !KOREADER_STORE.saveToFile()) {
    LOG_WRN("KRS", "Failed to persist KOReader match method");
  }
}

void getCustomHeaderLine(size_t slot, char* outBuf, size_t bufSize) {
  if (slot >= KOReaderCredentialStore::MAX_CUSTOM_HEADERS) {
    copyToBuffer("", outBuf, bufSize);
    return;
  }
  copyToBuffer(formatHttpHeaderLine(KOREADER_STORE.getCustomHeaders()[slot]), outBuf, bufSize);
}

void setCustomHeaderLine(size_t slot, const char* line, const bool save) {
  HttpHeader parsed;
  if (!parseHttpHeaderLine(line != nullptr ? line : "", parsed)) {
    return;
  }
  if (!KOREADER_STORE.setCustomHeader(slot, parsed.name, parsed.value)) {
    return;
  }
  if (save && !KOREADER_STORE.saveToFile()) {
    LOG_WRN("KRS", "Failed to persist KOReader custom header");
  }
}

void setCustomHeader(size_t slot, const char* name, const char* value, const bool save) {
  if (!KOREADER_STORE.setCustomHeader(slot, name != nullptr ? name : "", value != nullptr ? value : "")) {
    return;
  }
  if (save && !KOREADER_STORE.saveToFile()) {
    LOG_WRN("KRS", "Failed to persist KOReader custom header");
  }
}

uint8_t getActiveProfile() { return static_cast<uint8_t>(KOREADER_STORE.getActiveProfileIndex()); }

void setActiveProfile(const uint8_t index, const bool save) {
  if (!KOREADER_STORE.setActiveProfileIndex(index)) {
    return;
  }
  if (save && !KOREADER_STORE.saveToFile()) {
    LOG_WRN("KRS", "Failed to persist KOReader profile");
  }
}

void getProfileName(char* outBuf, size_t bufSize) { copyToBuffer(KOREADER_STORE.getProfileName(), outBuf, bufSize); }

void setProfileName(const char* value, const bool save) {
  KOREADER_STORE.setProfileName(value != nullptr ? value : "");
  if (save && !KOREADER_STORE.saveToFile()) {
    LOG_WRN("KRS", "Failed to persist KOReader profile name");
  }
}

void getProfileLabel(size_t index, char* outBuf, size_t bufSize) {
  if (index >= KOReaderCredentialStore::PROFILE_COUNT) {
    copyToBuffer("", outBuf, bufSize);
    return;
  }
  const auto& profile = KOREADER_STORE.getProfiles()[index];
  if (!profile.name.empty()) {
    copyToBuffer(profile.name, outBuf, bufSize);
    return;
  }
  copyToBuffer(std::to_string(index + 1), outBuf, bufSize);
}

void saveSettings() {
  if (!KOREADER_STORE.saveToFile()) {
    LOG_WRN("KRS", "Failed to persist KOReader settings");
  }
}

bool isSettingsActionSupported() { return core::FeatureCatalog::isEnabled("koreader_sync"); }

Activity* createSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, void* callbackCtx,
                                 void (*onComplete)(void* ctx), void (*onCompleteBool)(void* ctx, bool result)) {
  (void)callbackCtx;
  (void)onComplete;
  (void)onCompleteBool;
  return new KOReaderSettingsActivity(renderer, mappedInput);
}

}  // namespace

void registerFeature() {
#if ENABLE_INTEGRATIONS && ENABLE_KOREADER_SYNC
  core::LifecycleEntry lifecycleEntry{};
  lifecycleEntry.onSettingsLoaded = onSettingsLoaded;
  lifecycleEntry.onBackgroundNetworkReady = onBackgroundNetworkReady;
  lifecycleEntry.backgroundStartupDeferred = backgroundStartupDeferred;
  core::LifecycleRegistry::add(lifecycleEntry);

  core::KoreaderServiceApi api{};
  api.hasCredentials = hasCredentials;
  api.getUsername = getUsername;
  api.getPassword = getPassword;
  api.getServerUrl = getServerUrl;
  api.getMatchMethod = getMatchMethod;
  api.setUsername = setUsername;
  api.setPassword = setPassword;
  api.setServerUrl = setServerUrl;
  api.setMatchMethod = setMatchMethod;
  api.getCustomHeaderLine = getCustomHeaderLine;
  api.setCustomHeaderLine = setCustomHeaderLine;
  api.setCustomHeader = setCustomHeader;
  api.getActiveProfile = getActiveProfile;
  api.setActiveProfile = setActiveProfile;
  api.getProfileName = getProfileName;
  api.setProfileName = setProfileName;
  api.getProfileLabel = getProfileLabel;
  api.saveSettings = saveSettings;
  core::SyncServiceRegistry::setKoreaderApi(api);

  core::SettingsActionEntry settingsEntry{};
  settingsEntry.action = SettingAction::KOReaderSync;
  settingsEntry.isSupported = isSettingsActionSupported;
  settingsEntry.create = createSettingsActivity;
  core::SettingsActionRegistry::add(settingsEntry);
#endif
}

}  // namespace features::koreader_sync
