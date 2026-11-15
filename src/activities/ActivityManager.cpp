#include "ActivityManager.h"

#include <Arduino.h>
#include <FontCacheManager.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <HeapGuard.h>
#include <Logging.h>
#include <esp_system.h>

#include <algorithm>
#include <string>

#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "OpdsServerStore.h"
#include "boot_sleep/BootActivity.h"
#include "boot_sleep/SleepActivity.h"
#include "browser/OpdsBookBrowserActivity.h"
#include "core/features/FeatureModules.h"
#include "core/registries/HeapReclaimRegistry.h"
#include "core/registries/HomeActionRegistry.h"
#include "core/registries/ReaderRegistry.h"
#include "home/AlertActivity.h"
#include "home/CrashActivity.h"
#include "home/HomeActivity.h"
#include "home/MyLibraryActivity.h"
#if ENABLE_NOTES
#include "home/NotesActivity.h"
#endif
#include "home/RecentBooksActivity.h"
#include "home/RecentBooksGridActivity.h"
#include "network/CrossPointWebServerActivity.h"
#include "network/background/BackgroundWebServer.h"
#include "network/background/BackgroundWifiCoordinator.h"
#include "network/background/BackgroundWifiService.h"
#include "network/server/CrossPointWebServer.h"
#include "settings/OpdsServerListActivity.h"
#include "settings/SettingsActivity.h"
#include "util/FullScreenMessageActivity.h"

ActivityManager::ActivityManager(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : renderer(renderer), mappedInput(mappedInput), renderingMutex(xSemaphoreCreateMutex()) {
  if (renderingMutex == nullptr) {
    LOG_ERR("ACT", "Failed to create rendering mutex");
    return;
  }
  stackActivities.reserve(10);
}

ActivityManager::~ActivityManager() {
  if (renderTaskHandle != nullptr) {
    vTaskDelete(renderTaskHandle);
    renderTaskHandle = nullptr;
  }
  if (renderingMutex != nullptr) {
    vSemaphoreDelete(renderingMutex);
    renderingMutex = nullptr;
  }
}

bool ActivityManager::begin() {
  if (renderTaskHandle != nullptr) {
    return true;
  }
  if (renderingMutex == nullptr) {
    LOG_ERR("ACT", "Cannot create render task without a rendering mutex");
    return false;
  }
  xTaskCreate(&renderTaskTrampoline, "ActivityManagerRender",
              8192,              // Stack size
              this,              // Parameters
              1,                 // Priority
              &renderTaskHandle  // Task handle
  );
  if (renderTaskHandle == nullptr) {
    LOG_ERR("ACT", "Failed to create render task");
    return false;
  }
  return true;
}

void ActivityManager::renderTaskTrampoline(void* param) {
  auto* self = static_cast<ActivityManager*>(param);
  self->renderTaskLoop();
}

void ActivityManager::renderTaskLoop() {
  while (true) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    // Acquire the lock before reading currentActivity to avoid a TOCTOU race
    // where the main task deletes the activity between the null-check and render().
    RenderLock lock;
    if (currentActivity) {
      HalPowerManager::Lock powerLock;  // Ensure we don't go into low-power mode while rendering
      currentActivity->render(std::move(lock));
    }
    // Notify any task blocked in requestUpdateAndWait() that the render is done.
    TaskHandle_t waiter = nullptr;
    taskENTER_CRITICAL(nullptr);
    waiter = waitingTaskHandle;
    waitingTaskHandle = nullptr;
    taskEXIT_CRITICAL(nullptr);
    if (waiter) {
      xTaskNotify(waiter, 1, eIncrement);
    }
  }
}

void ActivityManager::loop() {
  if (currentActivity) {
    // Note: do not hold a lock here, the loop() method must be responsible for acquire one if needed
    currentActivity->loop();
  }

  // Pump the background web server if running (handles Calibre/KOReader auto-sync)
  if (backgroundServer && backgroundServer->isRunning()) {
    backgroundServer->handleClient();
  }

  processPendingActivities();
}

void ActivityManager::processPendingActivities() {
  bool activityChanged = false;

  while (pendingAction != PendingAction::None) {
    if (pendingAction == PendingAction::Pop) {
      RenderLock lock;

      if (!currentActivity) {
        // Should never happen in practice
        LOG_ERR("ACT", "Pop set but currentActivity is null; ignoring pop request");
        pendingAction = PendingAction::None;
        continue;
      }

      ActivityResult pendingResult = std::move(currentActivity->result);

      // Destroy the current activity
      exitActivity(lock);
      pendingAction = PendingAction::None;

      if (stackActivities.empty()) {
        LOG_DBG("ACT", "No more activities on stack, going home");
        lock.unlock();  // goHome may acquire its own lock
        goHome();
        continue;  // Will launch goHome immediately

      } else {
        currentActivity = std::move(stackActivities.back());
        stackActivities.pop_back();
        LOG_DBG("ACT", "Popped from activity stack, new size = %zu", stackActivities.size());
        LOG_INF("MEM", "enter %s: free=%u min=%u largest=%u", currentActivity->name.c_str(),
                static_cast<unsigned int>(ESP.getFreeHeap()), static_cast<unsigned int>(ESP.getMinFreeHeap()),
                static_cast<unsigned int>(heapguard::largestBlock()));
        activityChanged = true;
        // Handle result if necessary
        if (currentActivity->resultHandler) {
          LOG_DBG("ACT", "Handling result for popped activity");

          // Move it here to avoid the case where handler calling another startActivityForResult()
          auto handler = std::move(currentActivity->resultHandler);
          currentActivity->resultHandler = nullptr;
          lock.unlock();  // Handler may acquire its own lock
          handler(pendingResult);
        }

        // Request an update to ensure the popped activity gets re-rendered
        if (pendingAction == PendingAction::None) {
          requestUpdate();
        }
        applyEffectiveDarkMode();

        // Handler may request another pending action, we will handle it in the next loop iteration
        continue;
      }

    } else if (pendingAction == PendingAction::OpenReader) {
      RenderLock lock;
      if (currentActivity) {
        exitActivity(lock);
        while (!stackActivities.empty()) {
          LOG_INF("MEM", "exit %s: free=%u min=%u largest=%u", stackActivities.back()->name.c_str(),
                  static_cast<unsigned int>(ESP.getFreeHeap()), static_cast<unsigned int>(ESP.getMinFreeHeap()),
                  static_cast<unsigned int>(heapguard::largestBlock()));
          stackActivities.back()->onExit();
          stackActivities.pop_back();
        }
      }
      pendingAction = PendingAction::None;
      lock.unlock();
      completeOpenReader();
      activityChanged = true;
      continue;

    } else if (pendingActivity) {
      // Current activity has requested a new activity to be launched
      RenderLock lock;

      if (pendingAction == PendingAction::Replace) {
        // Destroy the current activity
        exitActivity(lock);
        // Clear the stack
        while (!stackActivities.empty()) {
          LOG_INF("MEM", "exit %s: free=%u min=%u largest=%u", stackActivities.back()->name.c_str(),
                  static_cast<unsigned int>(ESP.getFreeHeap()), static_cast<unsigned int>(ESP.getMinFreeHeap()),
                  static_cast<unsigned int>(heapguard::largestBlock()));
          stackActivities.back()->onExit();
          stackActivities.pop_back();
        }
      } else if (pendingAction == PendingAction::Push) {
        // Move current activity to stack
        stackActivities.push_back(std::move(currentActivity));
        LOG_DBG("ACT", "Pushed to activity stack, new size = %zu", stackActivities.size());
      }
      const bool replacedOutgoing = (pendingAction == PendingAction::Replace);
      pendingAction = PendingAction::None;
      currentActivity = std::move(pendingActivity);
      activityChanged = true;

      lock.unlock();

      // cppcheck-suppress knownConditionTrueFalse
      if (replacedOutgoing && !core::HeapReclaimRegistry::empty()) {
        core::HeapReclaimRegistry::releaseAll();
      }

      LOG_INF("MEM", "enter %s: free=%u min=%u largest=%u", currentActivity->name.c_str(),
              static_cast<unsigned int>(ESP.getFreeHeap()), static_cast<unsigned int>(ESP.getMinFreeHeap()),
              static_cast<unsigned int>(heapguard::largestBlock()));
      currentActivity->onEnter();
      applyEffectiveDarkMode();

      // onEnter may request another pending action, we will handle it in the next loop iteration
      continue;
    }
  }

  if (activityChanged) {
    mappedInput.clearTransientState();
  }

  if (APP_STATE.hasPendingAlert.load(std::memory_order_acquire) && pendingAction == PendingAction::None) {
    APP_STATE.hasPendingAlert.store(false, std::memory_order_relaxed);
    pushActivity(std::make_unique<AlertActivity>(renderer, mappedInput));
  }

  if (requestedUpdate) {
    requestedUpdate = false;
    // Using direct notification to signal the render task to update
    // Increment counter so multiple rapid calls won't be lost
    if (renderTaskHandle) {
      xTaskNotify(renderTaskHandle, 1, eIncrement);
    }
  }
}

void ActivityManager::exitActivity(const RenderLock& lock) {
  if (currentActivity) {
    const std::string activityName = currentActivity->name;
    currentActivity->onExit();
    currentActivity.reset();
    LOG_INF("MEM", "exit %s: free=%u min=%u largest=%u", activityName.c_str(),
            static_cast<unsigned int>(ESP.getFreeHeap()), static_cast<unsigned int>(ESP.getMinFreeHeap()),
            static_cast<unsigned int>(heapguard::largestBlock()));
  }
}

void ActivityManager::replaceActivity(std::unique_ptr<Activity>&& newActivity) {
  // Note: no lock here, this is usually called by loop() and we may run into deadlock
  if (currentActivity) {
    // Defer launch if we're currently in an activity, to avoid deleting the current activity
    // leading to the "delete this" problem
    pendingActivity = std::move(newActivity);
    pendingAction = PendingAction::Replace;
  } else {
    // No current activity, safe to launch immediately
    currentActivity = std::move(newActivity);
    LOG_INF("MEM", "enter %s: free=%u min=%u largest=%u", currentActivity->name.c_str(),
            static_cast<unsigned int>(ESP.getFreeHeap()), static_cast<unsigned int>(ESP.getMinFreeHeap()),
            static_cast<unsigned int>(heapguard::largestBlock()));
    currentActivity->onEnter();
    applyEffectiveDarkMode();
  }
}

void ActivityManager::goToFileTransfer(std::string returnBookPath) {
  replaceActivity(std::make_unique<CrossPointWebServerActivity>(renderer, mappedInput, std::move(returnBookPath)));
}

void ActivityManager::goToFileTransferOnCurrentNetwork() {
  replaceActivity(std::make_unique<CrossPointWebServerActivity>(renderer, mappedInput, std::string{},
                                                                /*joinCurrentNetwork=*/true));
}

void ActivityManager::goToSettings() { replaceActivity(std::make_unique<SettingsActivity>(renderer, mappedInput)); }

void ActivityManager::goToFileBrowser(std::string path) { goToMyLibrary(std::move(path)); }

void ActivityManager::goToMyLibrary(std::string path) {
  replaceActivity(std::make_unique<MyLibraryActivity>(renderer, mappedInput, std::move(path)));
}

void ActivityManager::goToRecentBooks() {
  if (SETTINGS.recentBooksView == CrossPointSettings::RECENT_BOOKS_GRID) {
    replaceActivity(std::make_unique<RecentBooksGridActivity>(renderer, mappedInput));
  } else {
    replaceActivity(std::make_unique<RecentBooksActivity>(renderer, mappedInput));
  }
}

void ActivityManager::goToTodo() {
  static const auto onBackCallback = [](void* ctx) { static_cast<ActivityManager*>(ctx)->goHome(); };
  if (Activity* todo =
          core::HomeActionRegistry::create("todo_planner", renderer, mappedInput, {false}, this, onBackCallback)) {
    replaceActivity(std::unique_ptr<Activity>(todo));
  }
}

void ActivityManager::goToNotes() {
#if ENABLE_NOTES
  if (core::FeatureModules::hasCapability(core::Capability::Notes)) {
    replaceActivity(std::make_unique<NotesActivity>(renderer, mappedInput));
    return;
  }
#endif
  goHome();
}

void ActivityManager::goToAnki() {
  if (Activity* anki = core::HomeActionRegistry::create("anki", renderer, mappedInput, {false}, nullptr, nullptr)) {
    replaceActivity(std::unique_ptr<Activity>(anki));
  }
}

void ActivityManager::goToBrowser() {
  const auto& servers = OPDS_STORE.getServers();
  // Skip the server picker when there's only one server configured
  if (servers.size() == 1) {
    replaceActivity(std::make_unique<OpdsBookBrowserActivity>(renderer, mappedInput, servers[0]));
  } else {
    replaceActivity(std::make_unique<OpdsServerListActivity>(renderer, mappedInput, true));
  }
}

void ActivityManager::goToReader(std::string path, const bool suppressBackRelease) {
  if (suppressBackRelease) {
    mappedInput.suppressNextBackRelease();
  }
  pendingReaderPath = std::move(path);
  if (currentActivity) {
    pendingAction = PendingAction::OpenReader;
    return;
  }
  completeOpenReader();
}

void ActivityManager::completeOpenReader() {
  static const auto onBackToLibrary = +[](void*, const std::string& bookPath) {
    const auto slash = bookPath.rfind('/');
    const std::string folder = (slash != std::string::npos && slash > 0) ? bookPath.substr(0, slash) : "/";
    activityManager.goToMyLibrary(folder);
  };
  static const auto onBackHome = +[](void*) { activityManager.goHome(); };

  // Server objects first, radio second: On-Charge's stop(false) would power the radio
  // off itself with no idle-reclaim wait, and releaseRadioForReader would see nothing to do.
  BackgroundWebServer::getInstance().stop(/*keepWifi=*/true);
  BackgroundWifiCoordinator::getInstance().releaseRadioForReader();
  // cppcheck-suppress knownConditionTrueFalse
  if (!core::HeapReclaimRegistry::empty()) {
    core::HeapReclaimRegistry::releaseAll();
  }

  const std::string path = std::move(pendingReaderPath);
  pendingReaderPath.clear();
  const auto result = core::ReaderRegistry::open(path, renderer, mappedInput, nullptr, onBackToLibrary, onBackHome);
  if (result.status == core::ReaderOpenResult::Status::Opened && result.activity) {
    currentActivity = std::unique_ptr<Activity>(result.activity);
    LOG_INF("MEM", "enter %s: free=%u min=%u largest=%u", currentActivity->name.c_str(),
            static_cast<unsigned int>(ESP.getFreeHeap()), static_cast<unsigned int>(ESP.getMinFreeHeap()),
            static_cast<unsigned int>(heapguard::largestBlock()));
    currentActivity->onEnter();
    applyEffectiveDarkMode();
    requestUpdate();
  } else {
    LOG_ERR("ACT", "Cannot open reader '%s' (status=%d): %s", path.c_str(), static_cast<int>(result.status),
            result.logMessage ? result.logMessage : "no reason given");
    goHome();
  }
}

void ActivityManager::goToSleep() {
  replaceActivity(std::make_unique<SleepActivity>(renderer, mappedInput));
  // Do not poll the outgoing activity again: input capture has stopped, so its
  // stale input state can still hold the Power press and fire a long-press
  // shortcut. Apply the replace only; SleepActivity renders in onEnter, before
  // the caller powers down. The outgoing activity's onExit still saves state.
  processPendingActivities();
}

void ActivityManager::goToBoot() { replaceActivity(std::make_unique<BootActivity>(renderer, mappedInput)); }

void ActivityManager::goToFullScreenMessage(std::string message, EpdFontFamily::Style style) {
  replaceActivity(std::make_unique<FullScreenMessageActivity>(renderer, mappedInput, std::move(message), style));
}

void ActivityManager::goToCrashReport() { replaceActivity(std::make_unique<CrashActivity>(renderer, mappedInput)); }

void ActivityManager::goHome() {
  // Full refresh only when leaving the reader — dense text ghosting is the main
  // case worth the flash. Home ↔ Settings and other list UIs stay on FAST_REFRESH;
  // see HomeActivity::render (pendingHomeFullRefresh gate). Wake-from-reader boot
  // sets the flag explicitly in main.cpp.
  if (isReaderActivity() && !APP_STATE.transparentSleepRestoredOnWake) {
    APP_STATE.pendingHomeFullRefresh = true;
  }
  replaceActivity(std::make_unique<HomeActivity>(renderer, mappedInput));
}

void ActivityManager::pushActivity(std::unique_ptr<Activity>&& activity) {
  if (pendingActivity) {
    // Should never happen in practice
    LOG_ERR("ACT", "pendingActivity while pushActivity is not expected");
    pendingActivity.reset();
  }
  pendingActivity = std::move(activity);
  pendingAction = PendingAction::Push;
}

void ActivityManager::popActivity() {
  if (pendingActivity) {
    // Should never happen in practice
    LOG_ERR("ACT", "pendingActivity while popActivity is not expected");
    pendingActivity.reset();
  }
  pendingAction = PendingAction::Pop;
}

bool ActivityManager::preventAutoSleep() const { return currentActivity && currentActivity->preventAutoSleep(); }

bool ActivityManager::isReaderActivity() const {
  return std::any_of(stackActivities.begin(), stackActivities.end(),
                     [](const auto& activity) { return activity->isReaderActivity(); }) ||
         (currentActivity && currentActivity->isReaderActivity());
}

bool ActivityManager::sleepsAsReader() const {
  return std::any_of(stackActivities.begin(), stackActivities.end(),
                     [](const auto& activity) { return activity->sleepsAsReader(); }) ||
         (currentActivity && currentActivity->sleepsAsReader());
}

void ActivityManager::applyEffectiveDarkMode() { renderer.setDarkMode(SETTINGS.effectiveDarkMode(isReaderActivity())); }

bool ActivityManager::skipLoopDelay() const {
  if (backgroundServer && backgroundServer->isRunning()) return true;
  return currentActivity && currentActivity->skipLoopDelay();
}

void ActivityManager::startBackgroundWebServer(std::unique_ptr<CrossPointWebServer>&& server) {
  stopBackgroundWebServer();
  backgroundServer = std::move(server);
  LOG_DBG("ACT", "Background web server started");
}

void ActivityManager::stopBackgroundWebServer() {
  if (backgroundServer) {
    backgroundServer->stop();
    backgroundServer.reset();
    LOG_DBG("ACT", "Background web server stopped");
  }
}

bool ActivityManager::hasBackgroundWebServer() const { return backgroundServer && backgroundServer->isRunning(); }

CrossPointWebServer* ActivityManager::getBackgroundWebServer() const { return backgroundServer.get(); }

bool ActivityManager::blocksBackgroundServer() const {
  if (currentActivity && currentActivity->blocksBackgroundServer()) {
    return true;
  }

  return std::any_of(stackActivities.begin(), stackActivities.end(),
                     [](const auto& activity) { return activity && activity->blocksBackgroundServer(); });
}

bool ActivityManager::showsStatusBarIp() const {
  if (currentActivity && currentActivity->showsStatusBarIp()) {
    return true;
  }

  return std::any_of(stackActivities.begin(), stackActivities.end(),
                     [](const auto& activity) { return activity && activity->showsStatusBarIp(); });
}

bool ActivityManager::showsGlobalStatusBar() const {
  return !currentActivity || currentActivity->showsGlobalStatusBar();
}

ScreenshotInfo ActivityManager::getScreenshotInfo() const {
  if (currentActivity) {
    return currentActivity->getScreenshotInfo();
  }
  return {};
}

std::string ActivityManager::currentActivityName() const {
  return currentActivity ? currentActivity->name : std::string();
}

unsigned ActivityManager::activityStackDepth() const { return static_cast<unsigned>(stackActivities.size()); }

void ActivityManager::requestUpdate(bool immediate) {
  if (immediate) {
    if (renderTaskHandle) {
      xTaskNotify(renderTaskHandle, 1, eIncrement);
    }
  } else {
    // Deferring the update until current loop is finished
    // This is to avoid multiple updates being requested in the same loop
    requestedUpdate = true;
  }
}

void ActivityManager::requestUpdateAndWait() {
  if (!renderTaskHandle) {
    return;
  }

  taskENTER_CRITICAL(nullptr);
  const auto currTaskHandler = xTaskGetCurrentTaskHandle();
  const auto mutexHolder = xSemaphoreGetMutexHolder(renderingMutex);
  const bool isRenderTask = (currTaskHandler == renderTaskHandle);
  const bool alreadyWaiting = (waitingTaskHandle != nullptr);
  const bool holdingRenderLock = (mutexHolder == currTaskHandler);
  if (!alreadyWaiting && !isRenderTask && !holdingRenderLock) {
    waitingTaskHandle = currTaskHandler;
  }
  taskEXIT_CRITICAL(nullptr);

  assert(!isRenderTask && "Render task cannot call requestUpdateAndWait()");
  assert(!alreadyWaiting && "Already waiting for a render to complete");
  assert(!holdingRenderLock && "Cannot call requestUpdateAndWait() while holding RenderLock");

  xTaskNotify(renderTaskHandle, 1, eIncrement);
  ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
}
// RenderLock

RenderLock::RenderLock() { isLocked = (xSemaphoreTake(activityManager.renderingMutex, portMAX_DELAY) == pdTRUE); }

RenderLock::RenderLock([[maybe_unused]] Activity&) {
  isLocked = (xSemaphoreTake(activityManager.renderingMutex, portMAX_DELAY) == pdTRUE);
}

RenderLock::~RenderLock() {
  if (isLocked) {
    const TaskHandle_t self = xTaskGetCurrentTaskHandle();
    const TaskHandle_t holder = xSemaphoreGetMutexHolder(activityManager.renderingMutex);
    if (holder != self) {
      LOG_ERR("RDL", "skip give (not holder): self='%s' holder='%s'", pcTaskGetName(self),
              holder ? pcTaskGetName(holder) : "<none>");
      return;
    }
    xSemaphoreGive(activityManager.renderingMutex);
    isLocked = false;
  }
}

void RenderLock::unlock() {
  if (isLocked) {
    const TaskHandle_t self = xTaskGetCurrentTaskHandle();
    const TaskHandle_t holder = xSemaphoreGetMutexHolder(activityManager.renderingMutex);
    if (holder != self) {
      LOG_ERR("RDL", "skip unlock give (not holder): self='%s' holder='%s'", pcTaskGetName(self),
              holder ? pcTaskGetName(holder) : "<none>");
      return;
    }
    xSemaphoreGive(activityManager.renderingMutex);
    isLocked = false;
  }
}

/**
 *
 * Checks if renderingMutex is busy.
 *
 * @return true if renderingMutex is busy, otherwise false.
 *
 */
bool RenderLock::peek() {
  if (xSemaphoreTake(activityManager.renderingMutex, 0) != pdTRUE) {
    return true;
  }
  xSemaphoreGive(activityManager.renderingMutex);
  return false;
};
