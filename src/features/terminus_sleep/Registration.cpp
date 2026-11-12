#include "features/terminus_sleep/Registration.h"

#include <ArduinoJson.h>
#include <FeatureFlags.h>
#include <HalStorage.h>
#include <HeapGuard.h>
#include <Logging.h>
#include <Memory.h>
#include <Stream.h>
#include <WebServer.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>

#include <cstring>

#include "CrossPointSettings.h"
#include "SpiBusMutex.h"
#include "activities/Activity.h"
#include "core/features/FeatureCatalog.h"
#include "core/features/FeatureModules.h"
#include "core/registries/HomeActionRegistry.h"
#include "core/registries/LifecycleRegistry.h"
#include "core/registries/WebRouteRegistry.h"
#include "features/terminus_sleep/RefreshEvidence.h"
#include "features/terminus_sleep/TrmnlViewActivity.h"
#include "network/background/BackgroundWebServer.h"
#include "network/background/BackgroundWifiService.h"
#include "network/html/TerminusPluginPageHtml.generated.h"
#include "network/server/WebUtils.h"
#include "util/TerminusApi.h"
#include "util/TerminusCredentialStore.h"
#include "util/TerminusRefreshPolicy.h"
#include "util/TimeSync.h"
#include "util/WallClockInterval.h"

namespace features::terminus_sleep {

#if ENABLE_TERMINUS_SLEEP
namespace {

// Download lands on a temp name, then gets renamed to trmnl_latest.<ext>
// where <ext> matches the sniffed content type. The extension matters: the
// sleep renderer dispatches by it (SleepActivity isBmpFile vs
// renderImageSleepScreen), so a PNG pinned under .bmp renders nothing.
static constexpr const char* TRMNL_TEMP_PATH = "/sleep/trmnl_latest.dl";
static constexpr const char* TRMNL_DEST_BMP = "/sleep/trmnl_latest.bmp";
static constexpr const char* TRMNL_DEST_PNG = "/sleep/trmnl_latest.png";
static constexpr const char* TRMNL_DEST_JPG = "/sleep/trmnl_latest.jpg";
static constexpr size_t TRMNL_MAX_MANIFEST_BYTES = 16u * 1024u;
static constexpr int TRMNL_HTTP_BUFFER_BYTES = 2048;
static constexpr uint32_t TRMNL_FETCH_WAIT_CAP_MS = 120000;

// Main-loop heartbeat state. Written by the dedicated fetch task and read by
// the main task; aligned 32-bit loads/stores are atomic on ESP32-C3.
static volatile uint32_t trmnlRefreshIntervalS = terminus_refresh::kDefaultIntervalS;
static volatile uint32_t trmnlLastAttemptEpoch = 0;
// Monotonic mirror of the above, recorded unconditionally. trmnlLastAttemptEpoch can only
// be written when the wall clock is usable, so without NTP it stays 0 and an epoch-based
// "due" test answers true on every background-server start, forever.
static volatile uint32_t trmnlLastAttemptMs = 0;
static volatile bool trmnlHaveAttempted = false;
// Where the last attempt got to, or why no attempt was made. Assigned static string literals only, so the volatile
// pointer swap is atomic and there is nothing to free. Reported by /api/terminus/status,
// which is the only way a client can learn the outcome: the fetch runs while the web
// server is deliberately stopped, so a client polling this endpoint during a fetch gets a
// connection failure, never fetch_running == true.
static const char* volatile fetchStage = "idle";

extern "C" esp_err_t arduino_esp_crt_bundle_attach(void* conf);

class BoundedManifestSink final : public Stream {
 public:
  size_t write(uint8_t byte) override { return write(&byte, 1); }

  size_t write(const uint8_t* buffer, size_t size) override {
    const size_t room = (body_.size() < TRMNL_MAX_MANIFEST_BYTES) ? TRMNL_MAX_MANIFEST_BYTES - body_.size() : 0;
    const size_t take = size < room ? size : room;
    if (take > 0) {
      body_.append(reinterpret_cast<const char*>(buffer), take);
    }
    if (take < size) {
      overflowed_ = true;
    }
    return size;
  }

  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }

  bool overflowed() const { return overflowed_; }
  std::string& body() { return body_; }

 private:
  std::string body_;
  bool overflowed_ = false;
};

struct VerifiedFileSink {
  const char* path = nullptr;
  HalFile file;
  size_t bytes = 0;
  bool opened = false;
  bool writeFailed = false;
  uint8_t magic[4] = {0, 0, 0, 0};
  size_t magicLen = 0;
};

// Map the first bytes of the downloaded image to the extension the sleep
// renderer keys its decoder choice on. Returns nullptr for unknown content.
static const char* destPathForMagic(const uint8_t* magic, size_t len) {
  if (len >= 2 && magic[0] == 'B' && magic[1] == 'M') {
    return TRMNL_DEST_BMP;
  }
  if (len >= 4 && magic[0] == 0x89 && magic[1] == 'P' && magic[2] == 'N' && magic[3] == 'G') {
    return TRMNL_DEST_PNG;
  }
  if (len >= 2 && magic[0] == 0xFF && magic[1] == 0xD8) {
    return TRMNL_DEST_JPG;
  }
  return nullptr;
}

static esp_err_t manifestEventHandler(esp_http_client_event_t* evt) {
  auto* sink = static_cast<BoundedManifestSink*>(evt->user_data);
  if (evt->event_id == HTTP_EVENT_ON_DATA && sink) {
    // Redirects are followed by performDisplayPoll(), so intermediate 3xx bodies
    // arrive here too; only the final 2xx payload is the manifest.
    const int status = esp_http_client_get_status_code(evt->client);
    if (status < 200 || status >= 300) {
      return ESP_OK;
    }
    sink->write(static_cast<const uint8_t*>(evt->data), static_cast<size_t>(evt->data_len));
    if (sink->overflowed()) {
      return ESP_FAIL;
    }
  }
  return ESP_OK;
}

// Download url to TRMNL_TEMP_PATH, sniff the content type, and move the file
// to the matching trmnl_latest.<ext>. Returns the final path, or nullptr on
// any failure (temp file is cleaned up).
static const char* downloadVerifiedImage(const std::string& url) {
  if (!terminus_api::isAllowedRemoteUrl(url)) {
    return nullptr;
  }

  const char* path = TRMNL_TEMP_PATH;
  VerifiedFileSink sink{};
  sink.path = path;
  {
    // SD and the e-ink panel share the SPI bus; every SD touch from this task
    // must hold SpiBusMutex or a concurrent display refresh trips the FreeRTOS
    // mutex-holder assert (queue.c:832) — that was the original on-device
    // crash, not the download itself.
    SpiBusMutex::Guard guard;
    Storage.ensureDirectoryExists("/sleep");
    if (Storage.exists(path)) {
      Storage.remove(path);
    }
    if (!Storage.openFileForWrite("TRMNL", path, sink.file)) {
      LOG_ERR("TRMNL", "Failed to open %s for image download", path);
      return nullptr;
    }
  }
  sink.opened = true;

  TimeSync::ensureTrustedClock();

  esp_http_client_config_t config = {};
  config.url = url.c_str();
  // No event handler: the body is read explicitly below so the SD write happens
  // outside the HTTP client's call stack.
  config.user_data = &sink;
  config.timeout_ms = 30000;
  config.buffer_size = TRMNL_HTTP_BUFFER_BYTES;
  config.buffer_size_tx = TRMNL_HTTP_BUFFER_BYTES;
  config.crt_bundle_attach = arduino_esp_crt_bundle_attach;

  esp_http_client_handle_t client = esp_http_client_init(&config);
  if (!client) {
    sink.file.close();
    Storage.remove(path);
    LOG_ERR("TRMNL", "Failed to create image HTTP client");
    return nullptr;
  }

  esp_http_client_set_header(client, "User-Agent", "CrossPoint-ESP32-" CROSSPOINT_VERSION);

  // Read the body ourselves instead of letting esp_http_client_perform() drive an
  // event handler that writes to SD from inside its data callback.
  //
  // The nesting was the whole reason this download needed its own 12 KB task: an SD
  // write through SpiBusMutex and SdFat, stacked on top of the HTTP client and lwIP
  // frames, overflowed the 8 KB bgwifi task. Reading into a heap buffer and writing
  // after the read returns makes those two peaks sequential rather than additive, so
  // the deep frame no longer exists. See docs/heap/hunt-5-terminus-stack.md.
  //
  // That matters for fragmentation, not just stack: the task's stack is heap
  // allocated and freed when it exits, and this heap has no compaction, so the freed
  // run leaves a hole of exactly its size -- the leading explanation for the
  // intermittent 12,288-byte contiguity loss in docs/FINDINGS.md. The buffer below is
  // heap rather than stack for the same reason the stack was the problem.
  auto buffer = makeUniqueNoThrow<uint8_t[]>(TRMNL_HTTP_BUFFER_BYTES);
  if (!buffer) {
    esp_http_client_cleanup(client);
    SpiBusMutex::Guard guard;
    sink.file.close();
    Storage.remove(path);
    fetchStage = "image-failed";
    LOG_ERR("TRMNL", "OOM: image read buffer (%d bytes)", TRMNL_HTTP_BUFFER_BYTES);
    return nullptr;
  }

  esp_err_t err = esp_http_client_open(client, 0);
  int code = 0;
  if (err == ESP_OK) {
    // Must run before get_status_code(): it is fetch_headers() that populates it.
    esp_http_client_fetch_headers(client);
    code = esp_http_client_get_status_code(client);

    while (true) {
      const int read = esp_http_client_read(client, reinterpret_cast<char*>(buffer.get()), TRMNL_HTTP_BUFFER_BYTES);
      if (read < 0) {
        err = ESP_FAIL;
        break;
      }
      if (read == 0) {
        break;  // complete: is_complete_data_received() is checked via bytes below
      }

      // Sniff the leading bytes for the content type, exactly as the old data
      // callback did, before any of it reaches the card.
      if (sink.magicLen < sizeof(sink.magic)) {
        const size_t take = static_cast<size_t>(read) < sizeof(sink.magic) - sink.magicLen
                                ? static_cast<size_t>(read)
                                : sizeof(sink.magic) - sink.magicLen;
        memcpy(sink.magic + sink.magicLen, buffer.get(), take);
        sink.magicLen += take;
      }

      // SD and the e-ink panel share the SPI bus, so every touch holds SpiBusMutex.
      // The guard is scoped to the write so it is not held across the next network
      // read, which can block for the full 30 s timeout.
      size_t written = 0;
      {
        SpiBusMutex::Guard guard;
        written = sink.file.write(buffer.get(), static_cast<size_t>(read));
      }
      sink.bytes += written;
      if (written != static_cast<size_t>(read)) {
        sink.writeFailed = true;
        err = ESP_FAIL;
        break;
      }
    }
  }
  // cleanup closes any open connection as well as freeing the client. Keeping
  // one owner for both operations also matches the native simulator shim.
  esp_http_client_cleanup(client);

  SpiBusMutex::Guard guard;
  sink.file.close();
  if (err != ESP_OK || code != 200 || sink.writeFailed || sink.bytes == 0) {
    Storage.remove(path);
    fetchStage = "image-failed";
    LOG_ERR("TRMNL", "Image download failed: HTTP %d err=%d written=%zu failed=%d", code, err, sink.bytes,
            sink.writeFailed ? 1 : 0);
    return nullptr;
  }

  const char* destPath = destPathForMagic(sink.magic, sink.magicLen);
  if (!destPath) {
    Storage.remove(path);
    fetchStage = "bad-image-type";
    LOG_ERR("TRMNL", "Image content not BMP/PNG/JPEG (magic %02x %02x %02x %02x)", sink.magic[0], sink.magic[1],
            sink.magic[2], sink.magic[3]);
    return nullptr;
  }

  // Drop every stale variant so an old pin under another extension can't
  // shadow or outlive the fresh image.
  for (const char* stale : {TRMNL_DEST_BMP, TRMNL_DEST_PNG, TRMNL_DEST_JPG}) {
    if (Storage.exists(stale)) {
      Storage.remove(stale);
    }
  }
  if (!Storage.rename(path, destPath)) {
    Storage.remove(path);
    LOG_ERR("TRMNL", "Failed to move image into place: %s", destPath);
    return nullptr;
  }

  LOG_INF("TRMNL", "Image downloaded (%zu bytes) -> %s", sink.bytes, destPath);
  return destPath;
}

static constexpr int TRMNL_MAX_REDIRECTS = 5;
static constexpr int TRMNL_MAX_REDIRECT_URL = 1024;

static bool isRedirectStatus(const int status) {
  return status == 301 || status == 302 || status == 303 || status == 307 || status == 308;
}

// esp_http_client_perform() with redirects followed here rather than by the
// client: its automatic redirect replays every custom header, so the device ID
// and Access-Token would go to whatever host a Location names.
static esp_err_t performDisplayPoll(esp_http_client_handle_t client, const std::string& displayUrl,
                                    const std::string& deviceId, const std::string& apiKey) {
  std::string currentUrl = displayUrl;
  for (int hop = 0;; ++hop) {
    const esp_err_t err = esp_http_client_perform(client);
    if (err != ESP_OK) return err;
    if (!isRedirectStatus(esp_http_client_get_status_code(client))) return ESP_OK;
    if (hop >= TRMNL_MAX_REDIRECTS) {
      LOG_ERR("TRMNL", "Too many redirects");
      return ESP_ERR_HTTP_MAX_REDIRECT;
    }

    // Cold path (once per hop): heap, not stack -- the fetch stack budget is
    // pinned by the static_asserts below.
    auto next = makeUniqueNoThrow<char[]>(TRMNL_MAX_REDIRECT_URL);
    if (!next || esp_http_client_set_redirection(client) != ESP_OK ||
        esp_http_client_get_url(client, next.get(), TRMNL_MAX_REDIRECT_URL) != ESP_OK) {
      LOG_ERR("TRMNL", "Redirect: could not read target URL");
      return ESP_FAIL;
    }

    switch (terminus_api::classifyRedirect(currentUrl, displayUrl, next.get())) {
      case terminus_api::RedirectAction::Refuse:
        LOG_ERR("TRMNL", "Refusing redirect to a non-HTTPS or downgraded target");
        return ESP_FAIL;
      case terminus_api::RedirectAction::FollowWithoutCredentials:
        LOG_INF("TRMNL", "Redirect: not sending device credentials to a different origin");
        esp_http_client_delete_header(client, "ID");
        esp_http_client_delete_header(client, "Access-Token");
        break;
      case terminus_api::RedirectAction::FollowWithCredentials:
        // Re-set in case an earlier hop left the origin and dropped them.
        esp_http_client_set_header(client, "ID", deviceId.c_str());
        esp_http_client_set_header(client, "Access-Token", apiKey.c_str());
        break;
    }
    currentUrl.assign(next.get());
  }
}

// Poll /api/display, get image_url, download, pin as next sleep screen.
static bool fetchAndPinTrmnlImage() {
  // Snapshot credentials before creating the HTTP client. The fetch runs on a
  // separate FreeRTOS task, so retaining references to the store would make
  // header pointers unsafe if a web request changed the setup mid-transfer.
  const std::string apiKey = TERMINUS_STORE.apiKey();
  const std::string deviceId = TERMINUS_STORE.deviceId();
  const std::string deviceModel = TERMINUS_STORE.deviceModel();
  const std::string configuredBase = TERMINUS_STORE.baseUrl();
  if (apiKey.empty() || deviceId.empty()) {
    LOG_INF("TRMNL", "No Terminus credentials configured");
    return false;
  }

  const std::string base = terminus_api::normalizeBaseUrl(configuredBase);
  if (!terminus_api::isAllowedRemoteUrl(base)) {
    LOG_ERR("TRMNL", "Refusing non-HTTPS base URL: %s", base.c_str());
    return false;
  }
  const std::string displayUrl = base + "/api/display";

  LOG_INF("TRMNL", "Polling %s (model=%s)", displayUrl.c_str(), deviceModel.c_str());

  TimeSync::ensureTrustedClock();

  std::string manifest;
  {
    BoundedManifestSink sink;
    esp_http_client_config_t config = {};
    config.url = displayUrl.c_str();
    config.event_handler = manifestEventHandler;
    config.user_data = &sink;
    config.timeout_ms = 10000;
    config.buffer_size = TRMNL_HTTP_BUFFER_BYTES;
    config.buffer_size_tx = TRMNL_HTTP_BUFFER_BYTES;
    config.crt_bundle_attach = arduino_esp_crt_bundle_attach;
    config.disable_auto_redirect = true;

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
      LOG_ERR("TRMNL", "Failed to create HTTP client");
      return false;
    }

    esp_http_client_set_header(client, "ID", deviceId.c_str());
    esp_http_client_set_header(client, "Access-Token", apiKey.c_str());
    esp_http_client_set_header(client, "Device-Model", deviceModel.c_str());
    esp_http_client_set_header(client, "Firmware-Version", CROSSPOINT_VERSION);
    esp_http_client_set_header(client, "User-Agent", "CrossPoint-ESP32-" CROSSPOINT_VERSION);

    const esp_err_t err = performDisplayPoll(client, displayUrl, deviceId, apiKey);
    const int code = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);

    if (err == ESP_OK && code == 200 && !sink.overflowed()) {
      manifest = std::move(sink.body());
      fetchStage = "manifest";
      LOG_INF("TRMNL", "Display manifest received (%zu bytes)", manifest.size());
    } else {
      fetchStage = "poll-failed";
      LOG_ERR("TRMNL", "Display poll failed: HTTP %d err=%d overflow=%d", code, err, sink.overflowed() ? 1 : 0);
    }
  }

  if (manifest.empty()) {
    return false;
  }

  terminus_api::DisplayManifest display;
  if (!terminus_api::parseDisplayManifest(manifest, display)) {
    fetchStage = "bad-manifest";
    LOG_ERR("TRMNL", "Invalid display manifest");
    return false;
  }

  trmnlRefreshIntervalS = display.refreshIntervalS;
  LOG_INF("TRMNL", "Server refresh interval: %u s", static_cast<unsigned>(trmnlRefreshIntervalS));

  LOG_INF("TRMNL", "Downloading image: %s", display.imageUrl.c_str());
  const char* pinnedPath = downloadVerifiedImage(display.imageUrl);
  if (!pinnedPath) {
    return false;
  }

  strncpy(SETTINGS.sleepPinnedPath, pinnedPath, sizeof(SETTINGS.sleepPinnedPath) - 1);
  SETTINGS.sleepPinnedPath[sizeof(SETTINGS.sleepPinnedPath) - 1] = '\0';
  bool settingsSaved = false;
  {
    SpiBusMutex::Guard guard;
    settingsSaved = SETTINGS.saveToFile();
  }
  if (!settingsSaved) {
    LOG_ERR("TRMNL", "Failed to persist Terminus sleep image settings");
    return false;
  }
  fetchStage = "ok";
  LOG_INF("TRMNL", "Terminus image pinned as next sleep screen");
  return true;
}

// Complete HTTP fetches peaked at 2,256 B on a dedicated task and 2,560 B on
// bgwifi's resident 8 KB stack (taskEntry/run frames). Keep a 2 KB safety
// margin and avoid the old 12,288-byte transient hole. Always-mode runs on
// bgwifi; this task remains for the on-charge main-loop path.
static constexpr uint32_t TRMNL_FETCH_TASK_STACK = 8192;
static constexpr uint32_t TRMNL_MEASURED_FETCH_STACK_PEAK = 2560;
static constexpr uint32_t TRMNL_FETCH_STACK_SAFETY_MARGIN = 2048;
static_assert(TRMNL_FETCH_TASK_STACK >= TRMNL_MEASURED_FETCH_STACK_PEAK + TRMNL_FETCH_STACK_SAFETY_MARGIN);
static_assert(BackgroundWifiService::taskStackBytes() >=
              TRMNL_MEASURED_FETCH_STACK_PEAK + TRMNL_FETCH_STACK_SAFETY_MARGIN);
// FreeRTOS also allocates a TCB alongside the stack; leave room so the preflight below
// does not pass only for xTaskCreate to fail on the overhead.
static constexpr uint32_t TRMNL_FETCH_TASK_OVERHEAD = 1024;

static volatile bool fetchTaskRunning = false;
static volatile bool fetchTaskResult = false;
static volatile uint32_t fetchTaskRetryAfterMs = 0;
static volatile bool forcedFetchRequested = false;
static volatile uint32_t fetchDeferDeadlineMs = 0;

static bool fetchTaskRetryActive() {
  return fetchTaskRetryAfterMs != 0 && static_cast<int32_t>(millis() - fetchTaskRetryAfterMs) < 0;
}

static void recordFetchAttempt(const bool result) {
  fetchTaskResult = result;
  trmnlLastAttemptMs = millis();
  trmnlHaveAttempted = true;
  const auto nowEpoch = static_cast<uint32_t>(time(nullptr));
  if (wallclock::clockUsable(nowEpoch)) {
    trmnlLastAttemptEpoch = nowEpoch;
  }
  if (!result) {
    // Hard backoff, independent of the wall clock. Without this the only pacing after a
    // failure was refreshDue()'s failure interval, which needs a usable clock -- so an
    // unsynced device retried as fast as the server could be restarted.
    fetchTaskRetryAfterMs = millis() + terminus_refresh::kFailureRetryIntervalS * 1000UL;
  }
}

static bool runFetchOnCurrentTask(const char* stackLabel, const uint32_t stackBytes) {
  fetchTaskRunning = true;
  fetchTaskResult = false;
  fetchStage = "starting";
  fetchTaskRetryAfterMs = 0;

  const bool result = fetchAndPinTrmnlImage();
  recordFetchAttempt(result);

  // ESP-IDF's ESP32-C3 FreeRTOS port defines StackType_t as uint8_t, so the
  // high-water mark is already expressed in bytes. The simulator mirrors that
  // contract without exposing the target-only StackType_t typedef.
  const uint32_t freeBytes = uxTaskGetStackHighWaterMark(nullptr);
  const uint32_t usedBytes = freeBytes < stackBytes ? stackBytes - freeBytes : 0;
  LOG_INF("TRMNL", "%s stack: %u of %u bytes used, %u free (%.0f%% margin)", stackLabel,
          static_cast<unsigned>(usedBytes), static_cast<unsigned>(stackBytes), static_cast<unsigned>(freeBytes),
          100.0 * freeBytes / stackBytes);

  fetchTaskRunning = false;
  return result;
}

static void terminusFetchTask(void*) {
  runFetchOnCurrentTask("Fetch task", TRMNL_FETCH_TASK_STACK);
  vTaskDelete(nullptr);
}

static bool startFetchTask() {
  const auto decision =
      terminus_refresh::classifyStart(fetchTaskRunning, fetchTaskRetryActive(),
                                      heapguard::canAllocate(TRMNL_FETCH_TASK_STACK + TRMNL_FETCH_TASK_OVERHEAD));

  switch (decision) {
    case terminus_refresh::StartDecision::AlreadyRunning:
      LOG_INF("TRMNL", "Fetch already in progress");
      return false;
    case terminus_refresh::StartDecision::DeferBackoff:
      LOG_INF("TRMNL", "Fetch start deferred by retry backoff");
      return false;
    case terminus_refresh::StartDecision::DeferNoHeap:
      // Deliberately NOT recordFetchAttempt(false): a FreeRTOS task stack is a heap
      // allocation, and a fragmented session may not have even 9 KB contiguous.
      // Waiting for the device to settle is normal, not a failed fetch. Arm only the retry
      // timer, which is also what keeps onBackgroundServerTick from recycling the web
      // server every second.
      fetchTaskRetryAfterMs = millis() + terminus_refresh::kFailureRetryIntervalS * 1000UL;
      fetchStage = "deferred-low-heap";
      LOG_INF("TRMNL", "Deferring fetch: no room for the %u B task stack (free=%zu, largest=%zu)",
              static_cast<unsigned>(TRMNL_FETCH_TASK_STACK + TRMNL_FETCH_TASK_OVERHEAD), heapguard::freeBytes(),
              heapguard::largestBlock());
      return false;
    case terminus_refresh::StartDecision::Start:
      break;
  }

  fetchTaskRunning = true;
  fetchTaskResult = false;
  fetchStage = "starting";
  fetchTaskRetryAfterMs = 0;
  if (xTaskCreate(&terminusFetchTask, "TerminusFetch", TRMNL_FETCH_TASK_STACK, nullptr, 1, nullptr) != pdPASS) {
    fetchTaskRunning = false;
    recordFetchAttempt(false);  // also arms the failure backoff
    LOG_ERR("TRMNL", "Failed to create fetch task");
    return false;
  }
  return true;
}

static void onStorageReady() { TERMINUS_STORE.load(); }

// Credentials as well as the setting: without this a configured-but-unpaired
// device started a fetch on every trigger only to fail inside
// fetchAndPinTrmnlImage().
static bool terminusFetchConfigured() {
  return CrossPointSettings::sleepModeActive(CrossPointSettings::TERMINUS_SLEEP) && TERMINUS_STORE.hasCredentials();
}

static bool hasPinnedTerminusImage() {
  return strncmp(SETTINGS.sleepPinnedPath, "/sleep/trmnl_latest.", strlen("/sleep/trmnl_latest.")) == 0 &&
         Storage.exists(SETTINGS.sleepPinnedPath);
}

static bool terminusFetchDue(const bool allowUnsetClock) {
  const auto nowEpoch = static_cast<uint32_t>(time(nullptr));
  if (!wallclock::clockUsable(nowEpoch)) {
    // Pace off millis() rather than answering "due" forever because no timestamp exists.
    return allowUnsetClock && terminus_refresh::refreshDueMonotonic(millis(), trmnlLastAttemptMs, trmnlHaveAttempted,
                                                                    fetchTaskResult, trmnlRefreshIntervalS);
  }
  return terminus_refresh::refreshDue(nowEpoch, trmnlLastAttemptEpoch, fetchTaskResult, trmnlRefreshIntervalS);
}

static bool waitForFetchTask(const uint32_t capMs) {
  const unsigned long deadline = millis() + capMs;
  while (fetchTaskRunning && millis() < deadline) {
    delay(50);
  }
  if (fetchTaskRunning) {
    LOG_ERR("TRMNL", "Fetch timed out after %u ms", capMs);
    return false;
  }
  return fetchTaskResult;
}

static void onBackgroundNetworkReady() {
  if (!TERMINUS_STORE.hasCredentials() || fetchTaskRunning || fetchTaskRetryActive() ||
      (!forcedFetchRequested && (!terminusFetchConfigured() || !terminusFetchDue(true)))) {
    return;
  }
  LOG_INF("TRMNL", "Network ready; fetching before background server startup");
  if (BG_WIFI.isRunning()) {
    // This hook is executing on bgwifi itself. The full un-nested download used
    // at most 2,256 bytes on a fresh task, so the existing 8 KB stack has ample margin
    // for taskEntry/run hook frames. No new heap block means no transient hole
    // can split the later EPUB inflate reservation.
    forcedFetchRequested = false;
    runFetchOnCurrentTask("bgwifi pre-server", BackgroundWifiService::taskStackBytes());
    return;
  }
  if (startFetchTask()) {
    forcedFetchRequested = false;
    fetchDeferDeadlineMs = millis() + TRMNL_FETCH_WAIT_CAP_MS;
  }
}

// Only the on-charge/main-loop dispatcher can leave async work here. Always-mode bgwifi
// completes the fetch synchronously in its pre-server window and returns false below.
static bool backgroundStartupDeferred() {
  if (!fetchTaskRunning) {
    return false;
  }
  if (static_cast<int32_t>(millis() - fetchDeferDeadlineMs) >= 0) {
    // Past the cap: let the server come up regardless. The fetch task is still alive and
    // will finish or fail on its own; holding the server down indefinitely is worse.
    LOG_ERR("TRMNL", "Fetch still running past %u ms cap; starting server anyway",
            static_cast<unsigned>(TRMNL_FETCH_WAIT_CAP_MS));
    return false;
  }
  return true;
}

static void onBackgroundServerTick() {
  if (!TERMINUS_STORE.hasCredentials() || fetchTaskRunning || fetchTaskRetryActive() ||
      (!forcedFetchRequested && (!terminusFetchConfigured() || !terminusFetchDue(false)))) {
    return;
  }

  // Recycle only the active server while preserving STA. The next bgwifi
  // pre-server hook performs the fetch on its existing stack; on-charge keeps
  // the asynchronous fallback so its main loop remains responsive.
  if (BG_WIFI.isServing()) {
    LOG_INF("TRMNL", "Refresh due; recycling background WiFi server");
    BG_WIFI.stop(/*keepWifi=*/true);
  } else if (BackgroundWebServer::getInstance().isRunning()) {
    LOG_INF("TRMNL", "Refresh due; recycling on-charge web server");
    BackgroundWebServer::getInstance().stop(/*keepWifi=*/true);
  }
}

static bool shouldRegisterTerminusRoutes() { return core::FeatureCatalog::isEnabled("terminus_sleep"); }

// Home/Extras entry for the foreground dashboard view. Gated on credentials as
// well as the feature: unpaired, the viewer can neither show a cached dashboard
// nor fetch one, so the row would be dead.
static bool shouldExposeTrmnlHomeAction(core::HomeActionEntry::HomeActionContext ctx) {
  (void)ctx;
  return core::FeatureCatalog::isEnabled("terminus_sleep") && TERMINUS_STORE.hasCredentials();
}

static Activity* createTrmnlHomeActionActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                               void* callbackCtx, void (*onBack)(void* ctx)) {
  (void)callbackCtx;
  (void)onBack;
  return new (std::nothrow) TrmnlViewActivity(renderer, mappedInput);
}

static void appendMachineStatus(JsonDocument& doc) {
  doc["configured"] = TERMINUS_STORE.hasCredentials();
  doc["device_id"] = TERMINUS_STORE.deviceId().c_str();
  doc["device_model"] = TERMINUS_STORE.deviceModel().c_str();
  doc["base_url"] = TERMINUS_STORE.baseUrl().c_str();
  doc["has_api_key"] = !TERMINUS_STORE.apiKey().empty();
  doc["sleep_enabled"] = CrossPointSettings::sleepModeActive(CrossPointSettings::TERMINUS_SLEEP);
  doc["timed_refresh_interval"] = SETTINGS.timedSleepRefreshInterval;
  doc["fetch_pending"] = static_cast<bool>(forcedFetchRequested);
  doc["fetch_running"] = static_cast<bool>(fetchTaskRunning);
  doc["last_fetch_ok"] = static_cast<bool>(fetchTaskResult);
  doc["last_attempt_epoch"] = static_cast<uint32_t>(trmnlLastAttemptEpoch);
  // Outcome reporting, because progress reporting is impossible: the fetch runs while
  // the web server is deliberately stopped, so a client polling this endpoint during a
  // fetch gets a connection failure, never fetch_running == true.
  doc["last_stage"] = fetchStage ? fetchStage : "idle";
  doc["last_attempt_age_s"] = trmnlHaveAttempted ? static_cast<uint32_t>((millis() - trmnlLastAttemptMs) / 1000UL) : 0;
  doc["have_attempted"] = static_cast<bool>(trmnlHaveAttempted);
  doc["server_refresh_seconds"] = static_cast<uint32_t>(trmnlRefreshIntervalS);

  RefreshEvidence evidence;
  {
    SpiBusMutex::Guard guard;
    loadRefreshEvidence(evidence);
  }
  JsonDocument evidenceDoc;
  deserializeJson(evidenceDoc, refreshEvidenceJson(evidence));
  doc["timed_refresh_evidence"].set(evidenceDoc.as<JsonObjectConst>());
}

void handleTerminusPluginPage(WebServer* server) {
  sendPrecompressedHtml(server, TerminusPluginPageHtml, TerminusPluginPageHtmlCompressedSize);
  LOG_DBG("WEB", "Served terminus plugin page");
}

void handleTerminusStatus(WebServer* server) {
  JsonDocument doc;
  appendMachineStatus(doc);
  std::string out;
  serializeJson(doc, out);
  server->send(200, "application/json", out.c_str());
}

void handleTerminusSave(WebServer* server) {
  if (fetchTaskRunning) {
    server->send(409, "application/json", "{\"error\":\"fetch in progress; retry after it completes\"}");
    return;
  }
  if (!server->hasArg("plain")) {
    server->send(400, "application/json", "{\"error\":\"missing body\"}");
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, server->arg("plain"))) {
    server->send(400, "application/json", "{\"error\":\"invalid json\"}");
    return;
  }
  const char* url = doc["base_url"] | "";
  const std::string baseUrl = terminus_api::normalizeBaseUrl(url);
  if (!terminus_api::isAllowedRemoteUrl(baseUrl)) {
    server->send(400, "application/json", "{\"error\":\"base_url must be https (or http to a private LAN IP)\"}");
    return;
  }
  const std::string apiKey =
      terminus_api::resolveSaveApiKey(doc["api_key"] | "", TERMINUS_STORE.apiKey(), TERMINUS_STORE.baseUrl(), baseUrl);
  const char* deviceId = doc["device_id"] | "";
  if (apiKey.empty() || deviceId[0] == '\0') {
    server->send(400, "application/json",
                 "{\"error\":\"api_key required (also when base_url changes) and device_id required\"}");
    return;
  }
  const char* model = doc["device_model"] | "";

  const int timedRefreshInterval = doc["timed_refresh_interval"] | CrossPointSettings::TIMED_REFRESH_SCREENSAVER;
  if (timedRefreshInterval < CrossPointSettings::TIMED_REFRESH_OFF ||
      timedRefreshInterval >= CrossPointSettings::TIMED_SLEEP_REFRESH_MODE_COUNT) {
    server->send(400, "application/json", "{\"error\":\"invalid timed_refresh_interval\"}");
    return;
  }
  const bool sleepEnabled = doc["sleep_enabled"] | true;

  TERMINUS_STORE.setApiKey(apiKey);
  TERMINUS_STORE.setDeviceId(deviceId);
  TERMINUS_STORE.setDeviceModel(model[0] == '\0' ? "xteink_x4" : model);
  TERMINUS_STORE.setBaseUrl(baseUrl);
  SETTINGS.terminusSleepEnabled = sleepEnabled ? 1 : 0;  // Legacy serialized mirror.
  if (sleepEnabled) {
    SETTINGS.sleepScreenSplit = CrossPointSettings::SLEEP_SPLIT_UNIFIED;
    SETTINGS.sleepScreen = CrossPointSettings::TERMINUS_SLEEP;
  } else {
    if (SETTINGS.sleepScreen == CrossPointSettings::TERMINUS_SLEEP) SETTINGS.sleepScreen = CrossPointSettings::DARK;
    if (SETTINGS.sleepScreenReader == CrossPointSettings::TERMINUS_SLEEP)
      SETTINGS.sleepScreenReader = CrossPointSettings::DARK;
    if (SETTINGS.sleepScreenHome == CrossPointSettings::TERMINUS_SLEEP)
      SETTINGS.sleepScreenHome = CrossPointSettings::DARK;
  }
  SETTINGS.timedSleepRefreshInterval = static_cast<uint8_t>(timedRefreshInterval);

  bool saved = false;
  {
    SpiBusMutex::Guard guard;
    saved = TERMINUS_STORE.save() && SETTINGS.saveToFile();
  }
  if (!saved) {
    server->send(500, "application/json", "{\"error\":\"failed to persist Terminus setup\"}");
    return;
  }
  forcedFetchRequested = sleepEnabled;
  server->send(200, "application/json",
               sleepEnabled ? "{\"status\":\"ok\",\"message\":\"Terminus setup saved; fetch scheduled\"}"
                            : "{\"status\":\"ok\",\"message\":\"Terminus setup saved\"}");
}

void handleTerminusTest(WebServer* server) {
  if (!TERMINUS_STORE.hasCredentials()) {
    server->send(400, "application/json", "{\"error\":\"not configured\"}");
    return;
  }
  if (fetchTaskRunning) {
    server->send(409, "application/json", "{\"error\":\"fetch already in progress\"}");
    return;
  }
  // A route-heavy running server leaves too little contiguous heap for a safe
  // fetch. Acknowledge first, then let the main-loop heartbeat recycle this
  // server and fetch in the pre-server window.
  forcedFetchRequested = true;
  server->send(202, "application/json",
               "{\"status\":\"accepted\",\"message\":\"Fetch scheduled; the web server will restart briefly\"}");
}

void handleTerminusClear(WebServer* server) {
  if (fetchTaskRunning) {
    server->send(409, "application/json", "{\"error\":\"fetch in progress; retry after it completes\"}");
    return;
  }
  bool saved = false;
  {
    SpiBusMutex::Guard guard;
    TERMINUS_STORE.clear();
    SETTINGS.terminusSleepEnabled = 0;
    if (SETTINGS.sleepScreen == CrossPointSettings::TERMINUS_SLEEP) SETTINGS.sleepScreen = CrossPointSettings::DARK;
    if (SETTINGS.sleepScreenReader == CrossPointSettings::TERMINUS_SLEEP)
      SETTINGS.sleepScreenReader = CrossPointSettings::DARK;
    if (SETTINGS.sleepScreenHome == CrossPointSettings::TERMINUS_SLEEP)
      SETTINGS.sleepScreenHome = CrossPointSettings::DARK;
    forcedFetchRequested = false;
    saved = SETTINGS.saveToFile();
  }
  if (!saved) {
    server->send(500, "application/json", "{\"error\":\"failed to persist cleared setup\"}");
    return;
  }
  server->send(200, "application/json", "{\"status\":\"ok\"}");
}

const core::WebRouteSpec kTerminusRoutes[] = {
    {"/plugins/terminus", HTTP_GET, handleTerminusPluginPage, nullptr},
    {"/api/terminus/status", HTTP_GET, handleTerminusStatus, nullptr},
    {"/api/terminus/save", HTTP_POST, handleTerminusSave, nullptr},
    {"/api/terminus/test", HTTP_POST, handleTerminusTest, nullptr},
    {"/api/terminus/clear", HTTP_POST, handleTerminusClear, nullptr},
};

}  // namespace
#endif

void registerFeature() {
#if ENABLE_TERMINUS_SLEEP
  if (!core::FeatureModules::hasCapability(core::Capability::TerminusSleep)) {
    return;
  }

  core::LifecycleEntry entry{};
  entry.onStorageReady = onStorageReady;
  entry.onBackgroundNetworkReady = onBackgroundNetworkReady;
  entry.backgroundStartupDeferred = backgroundStartupDeferred;
  entry.onBackgroundServerTick = onBackgroundServerTick;
  core::LifecycleRegistry::add(entry);

  core::WebRouteEntry webRouteEntry{};
  webRouteEntry.routeId = "terminus_plugin";
  webRouteEntry.shouldRegister = shouldRegisterTerminusRoutes;
  webRouteEntry.routes = kTerminusRoutes;
  webRouteEntry.routeCount = sizeof(kTerminusRoutes) / sizeof(kTerminusRoutes[0]);
  core::WebRouteRegistry::add(webRouteEntry);

  core::HomeActionEntry homeEntry{};
  homeEntry.actionId = "trmnl";
  homeEntry.shouldExpose = shouldExposeTrmnlHomeAction;
  homeEntry.create = createTrmnlHomeActionActivity;
  core::HomeActionRegistry::add(homeEntry);
#endif
}

#if ENABLE_TERMINUS_SLEEP
bool startTrmnlFetchAndWait(uint32_t capMs) {
  if (!startFetchTask()) {
    return false;
  }
  return waitForFetchTask(capMs);
}

bool shouldRefreshBeforeSleep() {
  return terminusFetchConfigured() && (!hasPinnedTerminusImage() || terminusFetchDue(true));
}

std::unique_ptr<Activity> makeChargingDashboard(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                const bool fromReader, const std::string& returnBookPath) {
  if (!core::FeatureCatalog::isEnabled("terminus_sleep") ||
      CrossPointSettings::effectiveSleepScreen(fromReader) != CrossPointSettings::TERMINUS_SLEEP ||
      !TERMINUS_STORE.hasCredentials()) {
    return nullptr;
  }
  auto dashboard =
      makeUniqueNoThrow<TrmnlViewActivity>(renderer, mappedInput, TrmnlViewActivity::Charging{returnBookPath});
  if (!dashboard) {
    LOG_ERR("TRMNL", "OOM: charging dashboard");
  }
  return dashboard;
}

bool fetchBusyOrBackingOff() { return fetchTaskRunning || fetchTaskRetryActive(); }

uint32_t currentRefreshIntervalSeconds() { return trmnlRefreshIntervalS; }

std::string machineStatusJson() {
  JsonDocument doc;
  appendMachineStatus(doc);
  std::string json;
  serializeJson(doc, json);
  return json;
}
#else
bool startTrmnlFetchAndWait(uint32_t) { return false; }
bool shouldRefreshBeforeSleep() { return false; }
std::unique_ptr<Activity> makeChargingDashboard(GfxRenderer&, MappedInputManager&, bool, const std::string&) {
  return nullptr;
}
bool fetchBusyOrBackingOff() { return false; }
uint32_t currentRefreshIntervalSeconds() { return terminus_refresh::kDefaultIntervalS; }
std::string machineStatusJson() { return R"({"configured":false,"timed_refresh_evidence":{"schema_version":1}})"; }
#endif

}  // namespace features::terminus_sleep
