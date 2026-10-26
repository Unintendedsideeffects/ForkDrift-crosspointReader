#include "CrossPointWebServerActivity.h"

#include <DNSServer.h>
#include <ESPmDNS.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <WiFi.h>
#include <esp_task_wdt.h>
#include <qrcode.h>

#include <algorithm>
#include <cstddef>
#include <new>

#include "CalibreConnectActivity.h"
#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "MappedInputManager.h"
#include "NetworkModeSelectionActivity.h"
#include "WifiSelectionActivity.h"
#include "components/ScreenComponents.h"
#include "components/UITheme.h"
#include "features/status_overlay/Layout.h"
#include "fontIds.h"
#include "network/background/BackgroundServerPolicy.h"
#include "network/background/BackgroundWebServer.h"
#include "network/background/BackgroundWifiService.h"
#include "network/wifi/WifiUtil.h"
#include "util/NetworkNames.h"
#include "util/TimeSync.h"

namespace {
// AP Mode configuration
constexpr const char* AP_PASSWORD = nullptr;  // Open network for ease of use
constexpr uint8_t AP_CHANNEL = 1;
constexpr uint8_t AP_MAX_CONNECTIONS = 4;

// DNS server for captive portal (redirects all DNS queries to our IP)
DNSServer* dnsServer = nullptr;
constexpr uint16_t DNS_PORT = 53;

// Task shutdown timeout
constexpr int TASK_EXIT_TIMEOUT_MS = 500;
constexpr int TASK_EXIT_POLL_MS = 10;
constexpr int TIME_SYNC_EXIT_TIMEOUT_MS = 5000;
std::atomic<bool> foregroundTimeSyncRunning{false};

// 0..4 bars from RSSI (dBm), with 3 dBm hysteresis on currentBars to suppress flicker.
int barsForRssi(int rssi, int currentBars) {
  static constexpr int RISE_DBM[] = {-85, -75, -65, -55};
  static constexpr int FALL_DBM[] = {-88, -78, -68, -58};
  int bars = std::clamp(currentBars, 0, 4);
  while (bars < 4 && rssi >= RISE_DBM[bars]) bars++;
  while (bars > 0 && rssi < FALL_DBM[bars - 1]) bars--;
  return bars;
}
}  // namespace

void CrossPointWebServerActivity::onEnter() {
  Activity::onEnter();

  LOG_DBG("WEBACT", "Free heap at onEnter: %d bytes", ESP.getFreeHeap());
  APP_STATE.fileTransferScreenActive = true;

  BackgroundWebServer::getInstance().stop(true);

  // Stop any background WiFi service — it would conflict on port 80
  if (BG_WIFI.isRunning()) {
    LOG_DBG("WEBACT", "Stopping background WiFi service for foreground use");
    BG_WIFI.stop(true);
  }

  // Reset state
  state = WebServerActivityState::MODE_SELECTION;
  networkMode = NetworkMode::JOIN_NETWORK;
  isApMode = false;
  connectedIP.clear();
  connectedSSID.clear();
  lastHandleClientTime = 0;
  requestUpdate();

  if (joinCurrentNetwork && hasStaWifiConnection()) {
    LOG_INF("WEBACT", "Remote request: serving on the current network");
    onNetworkModeSelected(NetworkMode::JOIN_NETWORK);
    return;
  }

  // Launch network mode selection subactivity
  LOG_DBG("WEBACT", "Launching NetworkModeSelectionActivity...");
  startActivityForResult(std::make_unique<NetworkModeSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) {
                           if (result.isCancelled) {
                             activityManager.goHome();
                           } else {
                             onNetworkModeSelected(std::get<NetworkModeResult>(result.data).mode);
                           }
                         });
}

void CrossPointWebServerActivity::onExit() {
  Activity::onExit();
  APP_STATE.fileTransferScreenActive = false;

  LOG_DBG("WEBACT", "Free heap at onExit start: %d bytes", ESP.getFreeHeap());

  state = WebServerActivityState::SHUTTING_DOWN;
  MDNS.end();

  // Stop the web server first (before disconnecting WiFi)
  stopWebServer();

  const unsigned long waitStart = millis();
  while (foregroundTimeSyncRunning.load(std::memory_order_acquire) &&
         millis() - waitStart < TIME_SYNC_EXIT_TIMEOUT_MS) {
    delay(TASK_EXIT_POLL_MS);
  }
  if (foregroundTimeSyncRunning.load(std::memory_order_acquire)) {
    LOG_WRN("WEBACT", "Time sync task still running during shutdown");
  }

  // Stop mDNS
  MDNS.end();

  // Stop DNS server if running (AP mode)
  if (dnsServer) {
    LOG_DBG("WEBACT", "Stopping DNS server...");
    dnsServer->stop();
    delete dnsServer;
    dnsServer = nullptr;
  }

  // Brief wait for LWIP stack to flush pending packets
  delay(50);

  // Disconnect WiFi gracefully
  if (isApMode) {
    LOG_DBG("WEBACT", "Stopping WiFi AP...");
    WiFi.softAPdisconnect(true);
  } else {
    LOG_DBG("WEBACT", "Disconnecting WiFi (graceful)...");
    WiFi.disconnect(false);  // false = don't erase credentials, send disconnect frame
  }
  delay(30);  // Allow disconnect frame to be sent

  LOG_DBG("WEBACT", "Setting WiFi mode OFF...");
  WiFi.mode(WIFI_OFF);
  delay(30);  // Allow WiFi hardware to power down

  LOG_DBG("WEBACT", "Free heap at onExit end: %d bytes", ESP.getFreeHeap());
}

void CrossPointWebServerActivity::onNetworkModeSelected(const NetworkMode mode) {
  const char* modeName = "Join Network";
  if (mode == NetworkMode::CONNECT_CALIBRE) {
    modeName = "Connect to Calibre";
  } else if (mode == NetworkMode::CREATE_HOTSPOT) {
    modeName = "Create Hotspot";
  }
  LOG_DBG("WEBACT", "Network mode selected: %s", modeName);

  networkMode = mode;
  isApMode = (mode == NetworkMode::CREATE_HOTSPOT);

  if (mode == NetworkMode::CONNECT_CALIBRE) {
    startActivityForResult(
        std::make_unique<CalibreConnectActivity>(renderer, mappedInput), [this](const ActivityResult& result) {
          state = WebServerActivityState::MODE_SELECTION;

          startActivityForResult(std::make_unique<NetworkModeSelectionActivity>(renderer, mappedInput),
                                 [this](const ActivityResult& result) {
                                   if (result.isCancelled) {
                                     activityManager.goHome();
                                   } else {
                                     onNetworkModeSelected(std::get<NetworkModeResult>(result.data).mode);
                                   }
                                 });
        });
    return;
  }

  if (mode == NetworkMode::JOIN_NETWORK) {
    // STA mode - launch WiFi selection
    LOG_DBG("WEBACT", "Turning on WiFi (STA mode)...");
    WiFi.mode(WIFI_STA);

    if (hasStaWifiConnection()) {
      connectedIP = WiFi.localIP().toString().c_str();
      connectedSSID = WiFi.SSID().c_str();
      onWifiSelectionComplete(true);
      return;
    }

    state = WebServerActivityState::WIFI_SELECTION;
    LOG_DBG("WEBACT", "Launching WifiSelectionActivity...");
    startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                           [this](const ActivityResult& result) {
                             if (!result.isCancelled) {
                               const auto& wifi = std::get<WifiResult>(result.data);
                               connectedIP = wifi.ip;
                               connectedSSID = wifi.ssid;
                             }
                             onWifiSelectionComplete(!result.isCancelled);
                           });
  } else {
    // AP mode - start access point
    state = WebServerActivityState::AP_STARTING;
    requestUpdate();
    startAccessPoint();
  }
}

void CrossPointWebServerActivity::onWifiSelectionComplete(const bool connected) {
  LOG_DBG("WEBACT", "WifiSelectionActivity completed, connected=%d", connected);

  if (connected) {
    // Get connection info before exiting subactivity
    isApMode = false;

    // Sync time via NTP in a background task — syncTimeWithNtpLowMemory() blocks up to 3s
    // and accesses the SD card (SETTINGS.saveToFile), so run it off the main task.
    foregroundTimeSyncRunning.store(true, std::memory_order_release);
    if (xTaskCreate(
            [](void*) {
              TimeSync::syncTimeWithNtpLowMemory();
              foregroundTimeSyncRunning.store(false, std::memory_order_release);
              vTaskDelete(nullptr);
            },
            "TimeSyncTask", 4096, nullptr, 1, nullptr) != pdPASS) {
      foregroundTimeSyncRunning.store(false, std::memory_order_release);
      LOG_ERR("WEBACT", "Failed to start time sync task");
    }

    // Start mDNS for hostname resolution
    {
      char hostname[40];
      NetworkNames::getDeviceHostname(hostname, sizeof(hostname));
      if (MDNS.begin(hostname)) {
        LOG_DBG("WEBACT", "mDNS started: http://%s.local/", hostname);
      }
    }

    // Start the web server
    startWebServer();
  } else {
    // User cancelled - go back to mode selection
    state = WebServerActivityState::MODE_SELECTION;

    startActivityForResult(std::make_unique<NetworkModeSelectionActivity>(renderer, mappedInput),
                           [this](const ActivityResult& result) {
                             if (result.isCancelled) {
                               activityManager.goHome();
                             } else {
                               onNetworkModeSelected(std::get<NetworkModeResult>(result.data).mode);
                             }
                           });
  }
}

void CrossPointWebServerActivity::startAccessPoint() {
  LOG_DBG("WEBACT", "Starting Access Point mode...");
  LOG_DBG("WEBACT", "Free heap before AP start: %d bytes", ESP.getFreeHeap());

  // Configure and start the AP
  WiFi.mode(WIFI_AP);
  delay(100);

  // Start soft AP
  char apSsid[40];
  NetworkNames::getApSsid(apSsid, sizeof(apSsid));
  bool apStarted;
  if (AP_PASSWORD && strlen(AP_PASSWORD) >= 8) {
    apStarted = WiFi.softAP(apSsid, AP_PASSWORD, AP_CHANNEL, false, AP_MAX_CONNECTIONS);
  } else {
    // Open network (no password)
    apStarted = WiFi.softAP(apSsid, nullptr, AP_CHANNEL, false, AP_MAX_CONNECTIONS);
  }

  if (!apStarted) {
    LOG_ERR("WEBACT", "ERROR: Failed to start Access Point!");
    activityManager.goHome();
    return;
  }

  delay(100);  // Wait for AP to fully initialize

  // Get AP IP address
  const IPAddress apIP = WiFi.softAPIP();
  char ipStr[16];
  snprintf(ipStr, sizeof(ipStr), "%d.%d.%d.%d", apIP[0], apIP[1], apIP[2], apIP[3]);
  connectedIP = ipStr;
  connectedSSID = apSsid;

  LOG_DBG("WEBACT", "Access Point started!");
  LOG_DBG("WEBACT", "SSID: %s", apSsid);
  LOG_DBG("WEBACT", "IP: %s", connectedIP.c_str());

  // Start mDNS for hostname resolution
  {
    char hostname[40];
    NetworkNames::getDeviceHostname(hostname, sizeof(hostname));
    if (MDNS.begin(hostname)) {
      LOG_DBG("WEBACT", "mDNS started: http://%s.local/", hostname);
    } else {
      LOG_DBG("WEBACT", "WARNING: mDNS failed to start");
    }
  }

  // Start DNS server for captive portal behavior
  // This redirects all DNS queries to our IP, making any domain typed resolve to us
  dnsServer = new (std::nothrow) DNSServer();
  if (dnsServer) {
    dnsServer->setErrorReplyCode(DNSReplyCode::NoError);
    dnsServer->start(DNS_PORT, "*", apIP);
    LOG_DBG("WEBACT", "DNS server started for captive portal");
  } else {
    LOG_ERR("WEBACT", "Failed to allocate DNS server; continuing without captive portal DNS");
  }

  LOG_DBG("WEBACT", "Free heap after AP start: %d bytes", ESP.getFreeHeap());

  // Start the web server
  startWebServer();
}

void CrossPointWebServerActivity::startWebServer() {
  LOG_DBG("WEBACT", "Starting web server...");

  // Create the web server instance
  webServer.reset(new (std::nothrow) CrossPointWebServer());
  if (!webServer) {
    LOG_ERR("WEBACT", "ERROR: Failed to allocate web server");
    activityManager.goHome();
    return;
  }

  webServer->begin();

  if (webServer->isRunning()) {
    state = WebServerActivityState::SERVER_RUNNING;
    LOG_DBG("WEBACT", "Web server started successfully");
    lastWifiBars = isApMode ? 0 : barsForRssi(WiFi.RSSI(), 0);

    // Force an immediate render since we're transitioning from a subactivity
    // that had its own rendering task. We need to make sure our display is shown.
    requestUpdate();
  } else {
    LOG_ERR("WEBACT", "ERROR: Failed to start web server!");
    webServer.reset();
    // Go back on error
    activityManager.goHome();
  }
}

void CrossPointWebServerActivity::stopWebServer() {
  if (webServer) {
    LOG_DBG("WEBACT", "Stopping web server...");
    webServer.reset();  // destructor calls stop(); no-op if not running
    LOG_DBG("WEBACT", "Web server stopped");
  }
}

bool CrossPointWebServerActivity::remoteSessionIdle() {
  if (!joinCurrentNetwork) {
    return false;
  }
  const uint32_t requests = webServer->getRequestCount();
  const unsigned long now = millis();
  if (lingerLastActivityMs == 0 || requests != lingerSeenRequests || webServer->transferInProgress()) {
    lingerSeenRequests = requests;
    lingerLastActivityMs = now;
    return false;
  }
  return background_server::evaluateLinger(now, lingerLastActivityMs) == background_server::LingerAction::EndSession;
}

void CrossPointWebServerActivity::exitToOrigin() {
  if (returnBookPath.empty()) {
    activityManager.goHome();
    return;
  }
  activityManager.goToReader(returnBookPath, true);
}

void CrossPointWebServerActivity::updateUploadProgress() {
  if (!webServer) return;

  const auto status = webServer->getWsUploadStatus();
  bool changed = false;

  if (status.inProgress) {
    if (status.received != lastProgressReceived || status.total != lastProgressTotal ||
        status.filename != currentUploadName) {
      lastProgressReceived = status.received;
      lastProgressTotal = status.total;
      currentUploadName = status.filename;
      changed = true;
    }
  } else if (lastProgressReceived != 0 || lastProgressTotal != 0) {
    lastProgressReceived = 0;
    lastProgressTotal = 0;
    currentUploadName.clear();
    changed = true;
  }

  if (status.lastCompleteAt != 0 && status.lastCompleteAt != lastCompleteAt) {
    lastCompleteAt = status.lastCompleteAt;
    lastCompleteName = status.lastCompleteName;
    changed = true;
  }

  // Clear completion message after 6 seconds
  if (lastCompleteAt > 0 && (millis() - lastCompleteAt) >= 6000) {
    lastCompleteAt = 0;
    lastCompleteName.clear();
    changed = true;
  }

  if (changed) {
    requestUpdate();
  }
}

void CrossPointWebServerActivity::loop() {
  // Handle different states
  if (state == WebServerActivityState::SERVER_RUNNING) {
    // Handle DNS requests for captive portal (AP mode only)
    if (isApMode && dnsServer) {
      dnsServer->processNextRequest();
    }

    // STA mode: Monitor WiFi connection health
    if (!isApMode && webServer && webServer->isRunning()) {
      static unsigned long lastWifiCheck = 0;
      if (millis() - lastWifiCheck > 2000) {  // Check every 2 seconds
        lastWifiCheck = millis();
        const wl_status_t wifiStatus = WiFi.status();
        // Driver auto-reconnect handles retries; abandon (via onGoHome) only
        // after WIFI_ABANDON_MS, otherwise the activity freezes on a blip.
        bool repaint = false;
        if (wifiStatus != WL_CONNECTED) {
          if (consecutiveDisconnects == 0) {
            firstDisconnectAt = millis();
            repaint = true;
          }
          consecutiveDisconnects++;
          LOG_DBG("WEBACT", "WiFi not connected (status=%d, consecutive=%d, total=%lu ms)", wifiStatus,
                  consecutiveDisconnects, millis() - firstDisconnectAt);
          if (millis() - firstDisconnectAt > WIFI_ABANDON_MS) {
            LOG_DBG("WEBACT", "WiFi unavailable for >%lu s; returning to network selection", WIFI_ABANDON_MS / 1000UL);
            state = WebServerActivityState::SHUTTING_DOWN;
            exitToOrigin();
            return;
          }
        } else {
          if (consecutiveDisconnects > 0) {
            LOG_DBG("WEBACT", "WiFi recovered after %d failed checks (%lu ms)", consecutiveDisconnects,
                    millis() - firstDisconnectAt);
            repaint = true;
          }
          consecutiveDisconnects = 0;
          firstDisconnectAt = 0;
          const int rssi = WiFi.RSSI();
          if (rssi < -75) {
            LOG_DBG("WEBACT", "Warning: Weak WiFi signal: %d dBm", rssi);
          }
          const int bars = barsForRssi(rssi, lastWifiBars);
          if (bars != lastWifiBars) {
            lastWifiBars = bars;
            repaint = true;
          }
        }
        if (repaint) requestUpdate();
      }
    }

    // Handle web server requests - maximize throughput with watchdog safety
    if (webServer && webServer->isRunning()) {
      const unsigned long timeSinceLastHandleClient = millis() - lastHandleClientTime;

      // Log if there's a significant gap between handleClient calls (>100ms)
      if (lastHandleClientTime > 0 && timeSinceLastHandleClient > 100) {
        LOG_DBG("WEBACT", "WARNING: %lu ms gap since last handleClient", timeSinceLastHandleClient);
      }

      // Reset watchdog BEFORE processing - HTTP header parsing can be slow
      esp_task_wdt_reset();

      // Process HTTP requests in tight loop for maximum throughput
      // Use fewer iterations for Calibre mode to allow more frequent UI updates
      const int maxIterations = (networkMode == NetworkMode::CONNECT_CALIBRE) ? 80 : 500;
      for (int i = 0; i < maxIterations && webServer->isRunning(); i++) {
        webServer->handleClient();
        // Reset watchdog every 32 iterations
        if ((i & 0x1F) == 0x1F) {
          esp_task_wdt_reset();
        }
        // Yield and check for exit button every 64 iterations
        if ((i & 0x3F) == 0x3F) {
          yield();
          // Force trigger an update of which buttons are being pressed so be have accurate state
          // for back button checking
          mappedInput.update();
          // Check for exit button inside loop for responsiveness
          if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
            exitToOrigin();
            return;
          }
        }
      }
      lastHandleClientTime = millis();

      // Update upload progress (for Calibre mode UI)
      updateUploadProgress();

      if (remoteSessionIdle()) {
        LOG_INF("WEBACT", "Remote transfer session idle; leaving File Transfer");
        exitToOrigin();
        return;
      }
    }

    // Handle exit on Back button (also check outside loop)
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      exitToOrigin();
      return;
    }
  }
}

void CrossPointWebServerActivity::render(RenderLock&&) {
  // Only render our own UI when server is running
  // Subactivities handle their own rendering
  if (state == WebServerActivityState::SERVER_RUNNING) {
    renderer.clearScreen();
    renderServerRunning();
    renderer.displayBuffer();
  } else if (state == WebServerActivityState::AP_STARTING) {
    renderer.clearScreen();
    const auto pageHeight = renderer.getScreenHeight();
    renderer.drawCenteredText(UI_12_FONT_ID, pageHeight / 2 - 20, tr(STR_STARTING_HOTSPOT), true, EpdFontFamily::BOLD);
    renderer.displayBuffer();
  }
}

void drawQRCode(const GfxRenderer& renderer, const int x, const int y, const std::string& data) {
  QRCode qrcode;
  uint8_t qrcodeBytes[qrcode_getBufferSize(4)];
  LOG_DBG("WEBACT", "QR Code (%lu): %s", data.length(), data.c_str());

  qrcode_initText(&qrcode, qrcodeBytes, 4, ECC_LOW, data.c_str());
  const uint8_t px = 6;  // pixels per module
  for (uint8_t cy = 0; cy < qrcode.size; cy++) {
    for (uint8_t cx = 0; cx < qrcode.size; cx++) {
      if (qrcode_getModule(&qrcode, cx, cy)) {
        renderer.fillRect(x + px * cx, y + px * cy, px, px, true);
      }
    }
  }
}

void CrossPointWebServerActivity::renderServerRunning() const {
  if (networkMode == NetworkMode::CONNECT_CALIBRE) {
    renderCalibreUI();
  } else {
    renderFileTransferUI();
  }
}

void CrossPointWebServerActivity::renderCalibreUI() const {
  constexpr int LINE_SPACING = 24;
  constexpr int SMALL_SPACING = 20;
  constexpr int SECTION_SPACING = 40;
  constexpr int TOP_PADDING = 14;

  const int top = features::status_overlay::topInset();
  renderer.drawCenteredText(UI_12_FONT_ID, 15 + top, tr(STR_CONNECT_TO_CALIBRE), true, EpdFontFamily::BOLD);
  renderWifiIndicator(15 + top);

  int y = 55 + TOP_PADDING + top;
  renderer.drawCenteredText(UI_10_FONT_ID, y, "Network", true, EpdFontFamily::BOLD);
  y += LINE_SPACING;

  const auto pageWidth = renderer.getScreenWidth();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const std::string ssidInfo = renderer.truncatedText(UI_10_FONT_ID, ("Network: " + connectedSSID).c_str(),
                                                      pageWidth - 2 * metrics.contentSidePadding);
  renderer.drawCenteredText(UI_10_FONT_ID, y, ssidInfo.c_str());
  renderer.drawCenteredText(UI_10_FONT_ID, y + LINE_SPACING, ("IP: " + connectedIP).c_str());

  y += LINE_SPACING * 2 + SECTION_SPACING;
  renderer.drawCenteredText(UI_10_FONT_ID, y, tr(STR_CALIBRE_SETUP), true, EpdFontFamily::BOLD);
  y += LINE_SPACING;
  renderer.drawCenteredText(SMALL_FONT_ID, y, "1) Install CrossPoint Reader plugin");
  renderer.drawCenteredText(SMALL_FONT_ID, y + SMALL_SPACING, "2) Be on the same WiFi network");
  renderer.drawCenteredText(SMALL_FONT_ID, y + SMALL_SPACING * 2, "3) In Calibre: \"Send to device\"");
  renderer.drawCenteredText(SMALL_FONT_ID, y + SMALL_SPACING * 3, "Keep this screen open while sending");

  y += SMALL_SPACING * 3 + SECTION_SPACING;
  renderer.drawCenteredText(UI_10_FONT_ID, y, tr(STR_CALIBRE_STATUS), true, EpdFontFamily::BOLD);
  y += LINE_SPACING;

  if (lastProgressTotal > 0 && lastProgressReceived <= lastProgressTotal) {
    std::string label = "Receiving";
    if (!currentUploadName.empty()) {
      label += ": " + currentUploadName;
      if (label.length() > 34) {
        label.replace(31, label.length() - 31, "...");
      }
    }
    renderer.drawCenteredText(SMALL_FONT_ID, y, label.c_str());
    constexpr int barWidth = 300;
    constexpr int barHeight = 16;
    const int barX = (renderer.getScreenWidth() - barWidth) / 2;
    ScreenComponents::drawProgressBar(renderer, barX, y + 22, barWidth, barHeight, lastProgressReceived,
                                      lastProgressTotal);
    y += 40;
  }

  if (lastCompleteAt > 0 && (millis() - lastCompleteAt) < 6000) {
    std::string msg = "Received: " + lastCompleteName;
    if (msg.length() > 36) {
      msg.replace(33, msg.length() - 33, "...");
    }
    renderer.drawCenteredText(SMALL_FONT_ID, y, msg.c_str());
  }

  const auto labels = mappedInput.mapLabels("« Exit", "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}

void CrossPointWebServerActivity::renderFileTransferUI() const {
  constexpr int LINE_SPACING = 28;
  constexpr int QR_TEXT_GAP_ROWS = 2;

  const int top = features::status_overlay::topInset();
  renderer.drawCenteredText(UI_12_FONT_ID, 15 + top, tr(STR_FILE_TRANSFER), true, EpdFontFamily::BOLD);

  if (!isApMode) {
    renderWifiIndicator(15 + top);
  }
  if (isApMode) {
    // AP mode stacks two QR codes (join hotspot, then open page). Each block is
    // four text rows plus a QR, packed tightly: with the STA gap rows the second
    // QR ran past the bottom of an 800 px screen.
    constexpr int QR_SIZE = 6 * 33;
    constexpr int QR_GAP = 8;
    const int qrX = (renderer.getScreenWidth() - QR_SIZE) / 2;
    int y = 55 + top;

    renderer.drawCenteredText(UI_10_FONT_ID, y, tr(STR_HOTSPOT_MODE), true, EpdFontFamily::BOLD);
    std::string ssidInfo = std::string(tr(STR_NETWORK_PREFIX)) + connectedSSID;
    renderer.drawCenteredText(UI_10_FONT_ID, y + LINE_SPACING, ssidInfo.c_str());
    renderer.drawCenteredText(SMALL_FONT_ID, y + LINE_SPACING * 2, tr(STR_CONNECT_WIFI_HINT));
    renderer.drawCenteredText(SMALL_FONT_ID, y + LINE_SPACING * 3, tr(STR_SCAN_QR_WIFI_HINT));
    const std::string wifiConfig = std::string("WIFI:S:") + connectedSSID + ";;";
    y += LINE_SPACING * 4 + QR_GAP;
    drawQRCode(renderer, qrX, y, wifiConfig);
    y += QR_SIZE + QR_GAP * 2;

    char _hn[40];
    NetworkNames::getDeviceHostname(_hn, sizeof(_hn));
    std::string hostnameUrl = std::string("http://") + _hn + ".local/";
    renderer.drawCenteredText(UI_10_FONT_ID, y, hostnameUrl.c_str(), true, EpdFontFamily::BOLD);
    std::string ipUrl = std::string(tr(STR_OR_HTTP_PREFIX)) + connectedIP + "/";
    renderer.drawCenteredText(SMALL_FONT_ID, y + LINE_SPACING, ipUrl.c_str());
    renderer.drawCenteredText(SMALL_FONT_ID, y + LINE_SPACING * 2, tr(STR_OPEN_URL_HINT));
    renderer.drawCenteredText(SMALL_FONT_ID, y + LINE_SPACING * 3, tr(STR_SCAN_QR_HINT));
    y += LINE_SPACING * 4 + QR_GAP;
    drawQRCode(renderer, qrX, y, hostnameUrl);
  } else {
    // STA mode display
    const int startY = 65 + top;

    const auto pageWidth = renderer.getScreenWidth();
    const auto& metrics = UITheme::getInstance().getMetrics();
    const std::string ssidInfo =
        renderer.truncatedText(UI_10_FONT_ID, (std::string(tr(STR_NETWORK_PREFIX)) + connectedSSID).c_str(),
                               pageWidth - 2 * metrics.contentSidePadding);
    renderer.drawCenteredText(UI_10_FONT_ID, startY, ssidInfo.c_str());

    std::string ipInfo = std::string(tr(STR_IP_ADDRESS_PREFIX)) + connectedIP;
    renderer.drawCenteredText(UI_10_FONT_ID, startY + LINE_SPACING, ipInfo.c_str());

    // Show web server URL prominently
    std::string webInfo = "http://" + connectedIP + "/";
    renderer.drawCenteredText(UI_10_FONT_ID, startY + LINE_SPACING * 2, webInfo.c_str(), true, EpdFontFamily::BOLD);

    // Also show hostname URL
    char _hn2[40];
    NetworkNames::getDeviceHostname(_hn2, sizeof(_hn2));
    std::string hostnameUrl = std::string(tr(STR_OR_HTTP_PREFIX)) + _hn2 + ".local/";
    renderer.drawCenteredText(SMALL_FONT_ID, startY + LINE_SPACING * 3, hostnameUrl.c_str());

    renderer.drawCenteredText(SMALL_FONT_ID, startY + LINE_SPACING * 4, tr(STR_OPEN_URL_HINT));
    renderer.drawCenteredText(SMALL_FONT_ID, startY + LINE_SPACING * 5, tr(STR_SCAN_QR_HINT));
    drawQRCode(renderer, (renderer.getScreenWidth() - 6 * 33) / 2, startY + LINE_SPACING * (6 + QR_TEXT_GAP_ROWS),
               webInfo);
  }

  const auto labels = mappedInput.mapLabels(tr(STR_EXIT), "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}

void CrossPointWebServerActivity::renderWifiIndicator(int subHeaderTop) const {
  constexpr int BAR_COUNT = 4;
  constexpr int BAR_WIDTH = 4;
  constexpr int BAR_GAP = 2;
  constexpr int ICON_HEIGHT = 14;
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int iconWidth = BAR_COUNT * BAR_WIDTH + (BAR_COUNT - 1) * BAR_GAP;
  const int iconRight = renderer.getScreenWidth() - metrics.contentSidePadding;
  const int iconLeft = iconRight - iconWidth;
  const int iconBottom = subHeaderTop + metrics.tabBarHeight - metrics.verticalSpacing;

  const bool wifiUp = (WiFi.status() == WL_CONNECTED) && (consecutiveDisconnects == 0);
  if (wifiUp) {
    for (int i = 0; i < BAR_COUNT; i++) {
      const int barHeight = (i + 1) * ICON_HEIGHT / BAR_COUNT;
      const int x = iconLeft + i * (BAR_WIDTH + BAR_GAP);
      const int y = iconBottom - barHeight;
      if (i < lastWifiBars) {
        renderer.fillRect(x, y, BAR_WIDTH, barHeight, true);
      } else {
        renderer.drawRect(x, y, BAR_WIDTH, barHeight, true);
      }
    }
  } else {
    const int xSize = ICON_HEIGHT;
    const int x0 = iconRight - xSize;
    const int y0 = iconBottom - xSize;
    renderer.drawLine(x0, y0, x0 + xSize, y0 + xSize, 2, true);
    renderer.drawLine(x0, y0 + xSize, x0 + xSize, y0, 2, true);
  }
}
