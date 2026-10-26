#pragma once
#include <freertos/FreeRTOS.h>

#include <atomic>
#include <climits>
#include <cstdint>
#include <string>

// Sentinel values for pendingBookmark fields (no bookmark pending).
inline constexpr uint16_t PENDING_BOOKMARK_SPINE_NONE = UINT16_MAX;
inline constexpr float PENDING_BOOKMARK_PROGRESS_NONE = -1.0f;

class CrossPointState {
  // Static instance
  static CrossPointState instance;

 public:
  static constexpr uint8_t SLEEP_RECENT_COUNT = 16;

  std::string openEpubPath;
  bool pendingScreenshot = false;
  // When non-sentinel, EpubReaderActivity resumes at this spine/progress on next open.
  // Set by BookmarksHomeActivity when the user selects a bookmark from the home screen.
  uint16_t pendingBookmarkSpine = PENDING_BOOKMARK_SPINE_NONE;
  float pendingBookmarkProgress = PENDING_BOOKMARK_PROGRESS_NONE;
  bool pendingHomeFullRefresh = false;
  uint8_t lastSleepImage = UINT8_MAX;
  bool wifiAutoConnectWaitingForNewCredential = false;
  uint16_t recentSleepImages[SLEEP_RECENT_COUNT] = {};  // circular buffer of recent wallpaper indices
  uint8_t recentSleepPos = 0;                           // next write slot
  uint8_t recentSleepFill = 0;                          // valid entries (0..SLEEP_RECENT_COUNT)
  uint8_t readerActivityLoadCount = 0;
  bool lastSleepFromReader = false;
  bool transparentSleepRestoredOnWake = false;
  bool showBootScreen = true;

  // Returns true if idx was shown within the last checkCount picks.
  // Walks backwards from the most recently written slot.
  bool isRecentSleep(uint16_t idx, uint8_t checkCount) const;

  void pushRecentSleep(uint16_t idx);
  ~CrossPointState() = default;

  // Get singleton instance
  static CrossPointState& getInstance() { return instance; }

  bool consumeTransparentSleepWakePaint() {
    if (!transparentSleepRestoredOnWake) {
      return false;
    }
    transparentSleepRestoredOnWake = false;
    return true;
  }

  bool saveToFile() const;

  bool loadFromFile();

  void setPendingOpenPath(std::string path);
  std::string takePendingOpenPath();
  void setPendingPageTurn(int8_t pageTurn);
  int8_t takePendingPageTurn();

  // POST /api/transfer-mode: the app asks to move onto File Transfer before a
  // heavy upload (leaving Home frees its carousel cache). Set by the HTTP task,
  // drained by the main loop.
  std::atomic<bool> pendingFileTransfer{false};
  // True while the File Transfer screen owns the network, so the endpoint can
  // answer "ready" instead of restarting the screen that is serving it.
  std::atomic<bool> fileTransferScreenActive{false};

  std::atomic<bool> hasPendingAlert{false};
  std::atomic<bool> pendingAlertGoHomeOnBack{false};
  char pendingAlertTitle[64] = {};
  char pendingAlertBody[256] = {};

 private:
  std::string pendingOpenPath;
  int8_t pendingPageTurn = 0;
};

// Helper macro to access settings
#define APP_STATE CrossPointState::getInstance()
