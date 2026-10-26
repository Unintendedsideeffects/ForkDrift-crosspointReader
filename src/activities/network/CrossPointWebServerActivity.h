#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <string>

#include "NetworkModeSelectionActivity.h"
#include "activities/Activity.h"
#include "network/server/CrossPointWebServer.h"

// Web server activity states
enum class WebServerActivityState {
  MODE_SELECTION,  // Choosing between Join Network, Calibre, and Create Hotspot
  WIFI_SELECTION,  // WiFi selection subactivity is active (for Join Network/Calibre mode)
  AP_STARTING,     // Starting Access Point mode
  SERVER_RUNNING,  // Web server is running and handling requests
  SHUTTING_DOWN    // Shutting down server and WiFi
};

/**
 * CrossPointWebServerActivity is the unified entry point for file transfer (File Transfer
 * on the home screen). NetworkModeSelectionActivity picks the mode:
 * - Join a Network (STA) — WiFi selection, then web file-transfer UI
 * - Connect to Calibre (STA) — launches CalibreConnectActivity for Calibre plugin setup
 * - Create Hotspot (AP) — access point and web file-transfer UI
 */
class CrossPointWebServerActivity final : public Activity {
  WebServerActivityState state = WebServerActivityState::MODE_SELECTION;
  std::string returnBookPath;
  // Entered from POST /api/transfer-mode: skip the mode prompt and serve on the
  // network the session already joined. Nobody is at the device to press Exit,
  // so the screen leaves on its own after the session linger with no traffic.
  bool joinCurrentNetwork = false;
  uint32_t lingerSeenRequests = 0;
  unsigned long lingerLastActivityMs = 0;

  // Network mode
  NetworkMode networkMode = NetworkMode::JOIN_NETWORK;
  bool isApMode = false;

  // Web server - owned by this activity
  std::unique_ptr<CrossPointWebServer> webServer;

  // Server status
  std::string connectedIP;
  std::string connectedSSID;  // For STA mode: network name, For AP mode: AP name

  // Upload progress tracking
  size_t lastProgressReceived = 0;
  size_t lastProgressTotal = 0;
  std::string currentUploadName;
  std::string lastCompleteName;
  unsigned long lastCompleteAt = 0;
  // Performance monitoring
  unsigned long lastHandleClientTime = 0;

  // Sustained WiFi-loss tracking; abandon only after WIFI_ABANDON_MS.
  int consecutiveDisconnects = 0;
  unsigned long firstDisconnectAt = 0;
  static constexpr unsigned long WIFI_ABANDON_MS = 5UL * 60UL * 1000UL;

  // Cached signal-strength bracket (0..4) for the WiFi indicator.
  int lastWifiBars = 0;
  void renderServerRunning() const;
  void renderCalibreUI() const;
  void renderFileTransferUI() const;
  void renderWifiIndicator(int subHeaderTop) const;

  void onNetworkModeSelected(NetworkMode mode);
  void onWifiSelectionComplete(bool connected);
  void startAccessPoint();
  void startWebServer();
  void stopWebServer();
  void updateUploadProgress();
  void exitToOrigin();
  bool remoteSessionIdle();

 public:
  explicit CrossPointWebServerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                       std::string returnBookPath = {}, bool joinCurrentNetwork = false)
      : Activity("CrossPointWebServer", renderer, mappedInput),
        returnBookPath(std::move(returnBookPath)),
        joinCurrentNetwork(joinCurrentNetwork) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool skipLoopDelay() override { return webServer && webServer->isRunning(); }
  bool preventAutoSleep() override { return webServer && webServer->isRunning(); }
  bool blocksBackgroundServer() override { return true; }
  bool showsStatusBarIp() const override { return true; }
};
