#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <cassert>
#include <memory>
#include <string>
#include <vector>

#include "GfxRenderer.h"
#include "MappedInputManager.h"
#include "util/ScreenshotInfo.h"

class Activity;             // forward declaration
class RenderLock;           // forward declaration
class CrossPointWebServer;  // forward declaration

/**
 * ActivityManager
 *
 * This mirrors the same concept of Activity in Android, where an activity represents a single screen of the UI. The
 * manager is responsible for launching activities, and ensuring that only one activity is active at a time.
 *
 * It also provides a stack mechanism to allow activities to launch sub-activities and get back the results when the
 * sub-activity is done. For example, CrossPointWebServerActivity can launch WifiSelectionActivity to let the user
 * choose a WiFi network and resume when selection completes.
 *
 * Main differences from Android's ActivityManager:
 * - No onPause/onResume, since we don't have a concept of background activities
 * - onActivityResult is implemented via a callback instead of a separate method, for simplicity
 */
class ActivityManager {
  friend class RenderLock;

 protected:
  GfxRenderer& renderer;
  MappedInputManager& mappedInput;
  std::vector<std::unique_ptr<Activity>> stackActivities;
  std::unique_ptr<Activity> currentActivity;

  void exitActivity(const RenderLock& lock);
  // Apply pending navigation and render requests without polling the current activity.
  void processPendingActivities();

  // Pending activity to be launched on next loop iteration
  std::unique_ptr<Activity> pendingActivity;
  enum class PendingAction { None, Push, Pop, Replace, OpenReader };
  PendingAction pendingAction = PendingAction::None;
  std::string pendingReaderPath;

  void completeOpenReader();

  // Task to render and display the activity
  TaskHandle_t renderTaskHandle = nullptr;
  static void renderTaskTrampoline(void* param);
  [[noreturn]] virtual void renderTaskLoop();

  // Set by requestUpdateAndWait(); read and cleared by the render task after render completes.
  // Note: only one waiting task is supported at a time.
  TaskHandle_t waitingTaskHandle = nullptr;

  // Mutex to protect rendering operations from race conditions
  // Must only be used via RenderLock
  SemaphoreHandle_t renderingMutex = nullptr;

  // Whether to trigger a render after the current loop()
  // This variable must only be set by the main loop, to avoid race conditions
  bool requestedUpdate = false;

 public:
  explicit ActivityManager(GfxRenderer& renderer, MappedInputManager& mappedInput);
  ~ActivityManager();

  // Read by activities that defer SD-heavy work to idle loops (main loop only,
  // same thread that writes requestedUpdate).
  bool isUpdateRequested() const { return requestedUpdate; }

  bool begin();
  void loop();

  // Will replace currentActivity and drop all activities on stack
  void replaceActivity(std::unique_ptr<Activity>&& newActivity);

  // goTo... functions are convenient wrapper for replaceActivity()
  void goToFileTransfer(std::string returnBookPath = {});
  void goToFileTransferOnCurrentNetwork();
  void goToSettings();
  void goToFileBrowser(std::string path = {});
  void goToMyLibrary(std::string path = {});
  void goToRecentBooks();
  void goToBrowser();
  void goToTodo();
  void goToReader(std::string path, bool suppressBackRelease = false);
  void goToSleep();
  void goToBoot();
  void goToFullScreenMessage(std::string message, EpdFontFamily::Style style = EpdFontFamily::REGULAR);
  void goToCrashReport();
  void goHome();
  void goToNotes();
  void goToAnki();

  // This will move current activity to stack instead of deleting it
  void pushActivity(std::unique_ptr<Activity>&& activity);

  // Remove the currentActivity, returning the last one on stack
  // Note: if popActivity() on last activity on the stack, we will goHome()
  void popActivity();

  bool preventAutoSleep() const;
  bool isReaderActivity() const;
  bool sleepsAsReader() const;
  void applyEffectiveDarkMode();
  bool skipLoopDelay() const;
  bool blocksBackgroundServer() const;
  bool showsStatusBarIp() const;
  bool showsGlobalStatusBar() const;
  ScreenshotInfo getScreenshotInfo() const;

  std::string currentActivityName() const;
  unsigned activityStackDepth() const;

  // If immediate is true, the update will be triggered immediately.
  // Otherwise, it will be deferred until the end of the current loop iteration.
  void requestUpdate(bool immediate = false);

  // Trigger a render and block until it completes.
  // Must NOT be called from the render task or while holding a RenderLock.
  void requestUpdateAndWait();

  // Background web server: runs silently alongside any activity, serving HTTP
  // requests without showing any UI. Used for WiFi auto-connect after sleep.
  void startBackgroundWebServer(std::unique_ptr<CrossPointWebServer>&& server);
  void stopBackgroundWebServer();
  bool hasBackgroundWebServer() const;
  CrossPointWebServer* getBackgroundWebServer() const;

  GfxRenderer& getRenderer() { return renderer; }
  MappedInputManager& getMappedInput() { return mappedInput; }

 protected:
  std::unique_ptr<CrossPointWebServer> backgroundServer;
};

extern ActivityManager activityManager;  // singleton, to be defined in main.cpp
