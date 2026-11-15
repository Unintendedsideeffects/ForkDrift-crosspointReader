#include "EpubReaderActivity.h"

#include <BookCachePath.h>
#include <Epub/Page.h>
#include <Epub/ParsedText.h>
#include <Epub/blocks/ImageBlock.h>
#include <Epub/blocks/TextBlock.h>
#include <FontCacheManager.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <HeapGuard.h>
#include <I18n.h>
#include <InflateReader.h>
#include <JsonSettingsIO.h>
#include <Logging.h>
#include <Memory.h>
#include <esp_system.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <limits>

#include "AnkiAddActivity.h"
#include "core/features/FeatureCatalog.h"
#include "core/registries/HeapReclaimRegistry.h"
#if ENABLE_TEXT_SELECTION
#include "ReaderOptionsMemoryPolicy.h"
#include "util/AnnotationStore.h"
#include "util/NotesStore.h"
#endif
#if ENABLE_ANNOTATIONS || ENABLE_BOOKMARKS
#include "util/HighlightExporter.h"
#endif
#if ENABLE_DICTIONARY
#include "DictionaryActivity.h"
#endif
#if ENABLE_BOOKMARKS
#include "BookmarkStore.h"
#include "EpubReaderBookmarkListActivity.h"
#endif
#if ENABLE_ANNOTATIONS
#include "EpubReaderHighlightListActivity.h"
#endif
#if ENABLE_READING_STATS
#include "BookReadingStats.h"
#include "BookStatsActivity.h"
#endif
#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "EpubReaderChapterSelectionActivity.h"
#include "EpubReaderFootnotesActivity.h"
#include "EpubReaderPercentSelectionActivity.h"
#include "EpubReaderUtils.h"
#if ENABLE_TEXT_SELECTION
#include "SelectionModel.h"
#endif
#include "core/OrientationManager.h"
#if ENABLE_READING_STATS
#include "GlobalReadingStats.h"
#include "ReadingStatsStore.h"
#endif
#include "KOReaderCredentialStore.h"
#include "KOReaderDocumentId.h"
#include "KOReaderPendingProgress.h"
#include "KOReaderSyncActivity.h"
#include "MappedInputManager.h"
#include "ProgressMapper.h"
#include "QrDisplayActivity.h"
#include "ReaderHeapRecoveryPolicy.h"
#include "ReaderUtils.h"
#include "SpiBusMutex.h"
#include "activities/util/ConfirmationActivity.h"
#include "activities/util/IntervalSelectionActivity.h"
#include "components/UITheme.h"
#include "features/epub/CoverThumbBake.h"
#include "features/status_overlay/Layout.h"
#include "features/status_overlay/ReaderContext.h"
#include "fontIds.h"
#include "network/background/BackgroundWebServer.h"
#include "network/background/BackgroundWifiCoordinator.h"
#include "network/background/BackgroundWifiService.h"
#include "util/CoverThumbHeapPolicy.h"
#include "util/CoverThumbSizes.h"
#include "util/RecentBooksStore.h"
#include "util/ScreenshotUtil.h"

// Defined in main.cpp — triggers deep sleep immediately.
void enterDeepSleep();

namespace {
// pagesPerRefresh now comes from SETTINGS.getRefreshFrequency()
constexpr uint8_t maxPageLoadRetryCount = 1;
constexpr uint32_t minHeapForFontPrewarm = 24 * 1024;

// A first-page open bakes the cover thumbs inline once the reader has sat idle
// this long, so the cover page is already on screen.
constexpr unsigned long kCoverThumbBakeIdleMs = 1500;

int copyCoverThumbSizesForEpub(const coverthumbs::Size* source, const int sourceCount, Epub::ThumbSize* dest,
                               const int destMax) {
  if (source == nullptr || dest == nullptr || sourceCount <= 0 || destMax <= 0) {
    return 0;
  }
  const int count = std::min(sourceCount, destMax);
  for (int i = 0; i < count; ++i) {
    dest[i] = Epub::ThumbSize{source[i].width, source[i].height};
  }
  return count;
}

constexpr uint16_t DEFAULT_AUTO_PAGE_TURN_INTERVAL_S = 30;
constexpr uint16_t MIN_AUTO_PAGE_TURN_INTERVAL_S = 5;
constexpr uint16_t MAX_AUTO_PAGE_TURN_INTERVAL_S = 120;

int clampPercent(int percent) {
  if (percent < 0) {
    return 0;
  }
  if (percent > 100) {
    return 100;
  }
  return percent;
}

int roundPercent(float percent) { return clampPercent(static_cast<int>(std::lround(percent))); }

uint16_t clampAutoPageTurnIntervalSeconds(const uint16_t seconds) {
  if (seconds < MIN_AUTO_PAGE_TURN_INTERVAL_S) {
    return MIN_AUTO_PAGE_TURN_INTERVAL_S;
  }
  if (seconds > MAX_AUTO_PAGE_TURN_INTERVAL_S) {
    return MAX_AUTO_PAGE_TURN_INTERVAL_S;
  }
  return seconds;
}

}  // namespace

ChapterPosition EpubReaderActivity::chapterPosition() const {
  if (section) {
    return {section->currentPage, static_cast<int>(section->pageCount)};
  }
  return {nextPageNumber, cachedChapterTotalPageCount};
}

int EpubReaderActivity::bookPercentFor(const ChapterPosition& position) const {
  if (!epub || epub->getBookSize() == 0 || !position.hasTotal()) {
    return 0;
  }
  return roundPercent(epub->calculateProgress(currentSpineIndex, position.chapterFraction()) * 100.0f);
}

float EpubReaderActivity::getCurrentBookProgressPercent() const {
  return static_cast<float>(bookPercentFor(chapterPosition()));
}

#if ENABLE_READING_STATS
void EpubReaderActivity::initializeCompletionPromptTrigger() {
  completionTriggerSpineIndex = -1;
  completionTriggerSpineProgress = 1.0f;
  completionPromptQueued = false;
  completionPromptShown = stats.isCompleted;

  if (!epub) {
    return;
  }

  const size_t bookSize = epub->getBookSize();
  const int spineCount = epub->getSpineItemsCount();
  if (bookSize == 0 || spineCount <= 0) {
    return;
  }

  size_t targetSize = (bookSize / 100) * 99 + (bookSize % 100) * 99 / 100;
  if (targetSize >= bookSize) {
    targetSize = bookSize - 1;
  }

  int targetSpineIndex = spineCount - 1;
  size_t prevCumulative = 0;

  const int found = epub->getSpineIndexForSize(targetSize);
  if (found >= 0) {
    targetSpineIndex = found;
    prevCumulative = (found > 0) ? epub->getCumulativeSpineItemSize(found - 1) : 0;
  }

  const size_t cumulative = epub->getCumulativeSpineItemSize(targetSpineIndex);
  const size_t spineSize = (cumulative > prevCumulative) ? (cumulative - prevCumulative) : 0;

  completionTriggerSpineIndex = targetSpineIndex;
  completionTriggerSpineProgress =
      (spineSize == 0) ? 0.0f : static_cast<float>(targetSize - prevCumulative) / static_cast<float>(spineSize);

  if (completionTriggerSpineProgress < 0.0f) {
    completionTriggerSpineProgress = 0.0f;
  } else if (completionTriggerSpineProgress > 1.0f) {
    completionTriggerSpineProgress = 1.0f;
  }
}

bool EpubReaderActivity::isAtOrPastCompletionTrigger() const {
  if (!epub || !section || section->pageCount == 0 || completionTriggerSpineIndex < 0) {
    return false;
  }

  if (currentSpineIndex > completionTriggerSpineIndex) {
    return true;
  }
  if (currentSpineIndex < completionTriggerSpineIndex) {
    return false;
  }

  const float chapterProgress = static_cast<float>(section->currentPage) / static_cast<float>(section->pageCount);
  return chapterProgress >= completionTriggerSpineProgress;
}

void EpubReaderActivity::queueCompletionPromptIfNeeded() {
  if (completionPromptShown || completionPromptQueued || stats.isCompleted || footnoteDepth > 0) {
    return;
  }

  if (isAtOrPastCompletionTrigger()) {
    completionPromptQueued = true;
  }
}
#endif  // ENABLE_READING_STATS

void EpubReaderActivity::resetPageLoadRetryState() {
  pageLoadRetrySpineIndex = -1;
  pageLoadRetryCount = 0;
}

void EpubReaderActivity::reclaimHeapForRender() {
  // Callers must already hold the RenderLock: this drops the section, and pageTurn()
  // takes the same lock before doing that for the same reason.
  //
  // The background servers are the big, safe win -- measured at ~22KB across
  // stop/delete on an X4 -- and both stops are idempotent. keepWifi=true matches
  // onEnter(): the association is cheap to hold and expensive to re-establish.
  if (BG_WIFI.isPendingOrRunning()) {
    BG_WIFI.stop(/*keepWifi=*/true);
  }
  BackgroundWebServer::getInstance().stop(/*keepWifi=*/true);

  // Dropping the resident section frees its CSS parser, LUTs and open file handle.
  // Deliberately NOT clearCache(): that deletes the on-disk section file and forces a
  // full re-index, which is the most allocation-hungry thing the reader can do and the
  // last thing to attempt while out of memory. Leaving the file intact makes the reload
  // below a cheap deserialize ("Cache found, skipping build").
  //
  // pageTurn() advances section->currentPage in place without touching nextPageNumber,
  // so the position has to be handed over explicitly or the reload lands on a stale
  // page -- the reload path assigns section->currentPage = nextPageNumber.
  if (section) {
    nextPageNumber = section->currentPage;
    section.reset();
  }
}

void EpubReaderActivity::renderReaderError(StrId messageId) {
  renderer.clearScreen();
  renderer.drawCenteredText(UI_12_FONT_ID, 300, I18N.get(messageId), true, EpdFontFamily::BOLD);
  renderer.displayBuffer();
  automaticPageTurnActive = false;
}

void EpubReaderActivity::onEnter() {
  Activity::onEnter();
  mappedInput.setReaderMode(true);

  // Start each reading session with a clean slate: an image that failed to
  // decode last session may simply have hit a transient low-heap moment, and
  // should get another chance rather than showing a placeholder forever.
  ImageBlock::clearSessionRenderFailures();

  // Both background servers must be down BEFORE the book load allocates, not after.
  //
  // blocksBackgroundServer() returns true for this activity, but it is only consulted from
  // main.cpp's loop — which runs after onEnter() has already loaded and laid out the book. So
  // the on-charge BackgroundWebServer was being torn down a tick too late: the load had
  // already failed. There is no heap compaction on this platform, so freeing after the fact
  // buys nothing; the ordering is the whole fix.
  //
  // Measured cost of leaving it up (X4, serial trace 2026-08-13): the server holds ~16 KB
  // (free 59,480 -> 75,660 across stop/delete), against a device that was observed reaching
  // min free 4,676 B at Home. That is the difference between a book opening and
  // "Failed to load EPUB".
  //
  // The radio goes too. The server objects were measured at ~16 KB, but the associated
  // STA radio is what left free heap at 28 KB mid-index in Always mode (2026-10-26) --
  // under the 32 KB floor, so chapters failed to index. Normally completeOpenReader()
  // already did this before the load; this covers routes that reach the reader without
  // it (boot resume, ReaderActivity). Once this activity exits, blocksBackgroundServer()
  // goes false and main.cpp's reconcile reconnects.
  BackgroundWebServer::getInstance().stop(/*keepWifi=*/true);
  BackgroundWifiCoordinator::getInstance().releaseRadioForReader();

  if (!epub) {
    // Should be unreachable -- the factory returns nullptr rather than an
    // activity with no book -- but a silent return here renders an empty reader
    // with nothing on serial to say why.
    LOG_ERR("ERS", "onEnter with no Epub; nothing to read");
    return;
  }

  // Configure screen orientation based on settings
  // NOTE: This affects layout math and must be applied before any render calls.
  ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);

  epub->setupCacheDir();

  HalFile f;
  if (Storage.openFileForRead("ERS", epub->getCachePath() + "/progress.bin", f)) {
    uint8_t data[10];
    const int dataSize = f.read(data, sizeof(data));
    int loadedPageCount = 0;
    std::optional<uint32_t> loadedOffset;
    int loadedSpine = 0;
    int loadedPage = 0;
    if (EpubReaderUtils::decodeProgressBytes(data, static_cast<size_t>(dataSize), loadedSpine, loadedPage,
                                             loadedPageCount, loadedOffset)) {
      currentSpineIndex = loadedSpine;
      nextPageNumber = loadedPage;
      if (nextPageNumber == UINT16_MAX) {
        LOG_DBG("ERS", "Ignoring stale last-page sentinel from progress cache");
        nextPageNumber = 0;
      }
      cachedSpineIndex = currentSpineIndex;
      LOG_DBG("ERS", "Loaded cache: %d, %d", currentSpineIndex, nextPageNumber);
      if (dataSize == 6 || dataSize == 10) {
        cachedChapterTotalPageCount = loadedPageCount;
        cachedChapterPageNumber = nextPageNumber;
      }
      if (dataSize == 10) {
        cachedVisibleTextOffset = loadedOffset;
      }
    }
  }
  // Cover thumbs are retried only when the book opens on its first page. A failed
  // attempt at arrival (upload / OPDS) is not retried at Home or mid-book.
  const bool openedAtFirstPage = currentSpineIndex == 0 && nextPageNumber == 0;

  // We may want a better condition to detect if we are opening for the first time.
  // This will trigger if the book is re-opened at Chapter 0.
  if (currentSpineIndex == 0) {
    int textSpineIndex = epub->getSpineIndexForTextReference();
    if (textSpineIndex != 0) {
      currentSpineIndex = textSpineIndex;
      cachedVisibleTextOffset.reset();
      LOG_DBG("ERS", "Opened for first time, navigating to text reference at index %d", textSpineIndex);
    }
  }

  // Save current epub as last opened epub and add to recent books
  APP_STATE.openEpubPath = epub->getPath();
  APP_STATE.saveToFile();
  // Store the [HEIGHT] template, not a concrete size: consumers derive their
  // own sizes via UITheme::getCoverThumbPath (Pokemon square, carousel, grid).
  RECENT_BOOKS.addBook(epub->getPath(), epub->getTitle(), epub->getAuthor(), epub->getThumbBmpPath());

#if ENABLE_PER_BOOK_SETTINGS
  {
    BookSettingsOverride snapshot;
    snapshot.captureFromGlobals();
    BookSettingsOverride::load(epub->getCachePath(), bookOverride);
    BookSettingsScope::setActive(&bookOverride, epub->getCachePath(), snapshot);
    if (bookOverride.enabled && bookOverride.anySet()) {
      bookOverride.applyToGlobals();
      bookOverrideApplied = true;
      LOG_INF("ERS", "Per-book settings applied");
    }
  }
#endif
#if ENABLE_ANNOTATIONS
  ANNOTATIONS.loadForBook(epub->getCachePath());
#endif
  bool bookmarkJump = false;
#if ENABLE_BOOKMARKS
  BOOKMARKS.loadForBook(epub->getPath(), epub->getTitle(), epub->getAuthor(), "epub");
  if (APP_STATE.pendingBookmarkSpine != PENDING_BOOKMARK_SPINE_NONE && APP_STATE.pendingBookmarkProgress >= 0.0f) {
    currentSpineIndex = APP_STATE.pendingBookmarkSpine;
    pendingSpineProgress = APP_STATE.pendingBookmarkProgress;
    APP_STATE.pendingBookmarkSpine = PENDING_BOOKMARK_SPINE_NONE;
    APP_STATE.pendingBookmarkProgress = PENDING_BOOKMARK_PROGRESS_NONE;
    bookmarkJump = true;
  }
#endif
  if (bookmarkJump) {
    discardLinkStackFile(epub->getCachePath());
  } else {
    loadLinkStack();
  }

#if ENABLE_READING_STATS
  ReadingStatsStore::getInstance().beginSession(epub->getCachePath(), epub->getPath(), epub->getTitle(),
                                                epub->getAuthor(), epub->getThumbBmpPath(240));
  stats = BookReadingStats::load(epub->getCachePath());
  sessionStartMs = millis();
  globalStats = GlobalReadingStats::load();
  initializeCompletionPromptTrigger();
#endif  // ENABLE_READING_STATS

  pendingCoverThumbBake_ = openedAtFirstPage;
  lastReaderInputMs_ = millis();

  // Trigger first update
  requestUpdate();
}

void EpubReaderActivity::onExit() {
  mappedInput.setReaderMode(false);
  features::status_overlay::clearReaderContext();

  if (section) {
    persistRenderedPosition();
    queueKOReaderPushOnClose();
  } else if (epub) {
    saveProgress(currentSpineIndex, nextPageNumber, cachedChapterTotalPageCount);
  }

  Activity::onExit();

  if (auto* fcm = renderer.getFontCacheManager()) {
    fcm->clearCache();
  }

  // Restore the global UI orientation for the rest of the UI
  OrientationManager::applyUiOrientation(renderer);

  APP_STATE.readerActivityLoadCount = 0;
  APP_STATE.saveToFile();

  if (footnoteDepth > 0 && epub) {
    saveLinkStack();
  }

#if ENABLE_READING_STATS
  if (epub) {
    ReadingStatsStore::getInstance().endSession();
    stats = BookReadingStats::load(epub->getCachePath());
    globalStats = GlobalReadingStats::load();
  }
#endif  // ENABLE_READING_STATS

  section.reset();

#if ENABLE_TEXT_SELECTION
  selectionBaseSnapshot.reset();
  selectionSnapshotFallback = false;
  invalidateSelectionPageIndex();
  selModel.words.clear();
  selectionPreviousRuns.clear();
  selectionCurrentRuns.clear();
#endif

#if ENABLE_BOOKMARKS
  BOOKMARKS.unload();
#endif
#if ENABLE_PER_BOOK_SETTINGS
  BookSettingsScope::clearActive();
  if (bookOverrideApplied || bookOverride.enabled) {
    // Drop per-book values from RAM; disk globals were never touched.
    SETTINGS.loadFromFile();
    bookOverrideApplied = false;
  }
#endif
#if ENABLE_ANNOTATIONS
  ANNOTATIONS.unload();
#endif

#if ENABLE_READING_STATS
  if (pendingReadFolderMove && epub) {
    ReadFolderMoveParams params{epub->getPath(), epub->getCachePath(), epub->getTitle()};
    epub.reset();
    moveReadFolder(&params);
  } else {
#endif  // ENABLE_READING_STATS
    epub.reset();
#if ENABLE_READING_STATS
  }
#endif  // ENABLE_READING_STATS

  pendingCoverThumbBake_ = false;
  InflateReader::releaseSharedWindow();
}

void EpubReaderActivity::loop() {
  if (!epub) {
    // Should never happen
    finish();
    return;
  }

  if (truncatedIndexRetryPending_) {
    truncatedIndexRetryPending_ = false;
    reclaimAfterIndexPressure();
    requestUpdate();
    return;
  }

  if (heapDirtyFromIndexing_) {
    const unsigned long now = millis();
    const bool retryDue = heapDefragRetryAfterMs_ == 0 || static_cast<long>(now - heapDefragRetryAfterMs_) >= 0;
    if (retryDue) {
      const uint32_t largestBlock = static_cast<uint32_t>(heapguard::largestBlock());
      const auto action =
          reader_heap_recovery::decideAfterIndex(section != nullptr, largestBlock, heapDefragReclaimAttempts_);
      LOG_INF("ERS", "Post-index heap: free=%u largest=%u action=%u attempts=%u",
              static_cast<unsigned>(heapguard::freeBytes()), static_cast<unsigned>(largestBlock),
              static_cast<unsigned>(action), static_cast<unsigned>(heapDefragReclaimAttempts_));
      if (action == reader_heap_recovery::AfterIndexAction::Continue) {
        heapDirtyFromIndexing_ = false;
        heapDefragRetryAfterMs_ = 0;
        heapDefragReclaimAttempts_ = 0;
      } else if (action == reader_heap_recovery::AfterIndexAction::Reclaim) {
        reclaimAfterIndexPressure();
        heapDefragReclaimAttempts_ = static_cast<uint8_t>(heapDefragReclaimAttempts_ + 1);
        heapDefragRetryAfterMs_ = now + 1000;
      } else {
        LOG_WRN("ERS", "Post-index heap still tight after reclaim; continuing without restart");
        heapDirtyFromIndexing_ = false;
        heapDefragRetryAfterMs_ = 0;
        heapDefragReclaimAttempts_ = 0;
      }
    }
  }

  if (mappedInput.wasAnyPressed() || mappedInput.wasAnyReleased()) {
    lastReaderInputMs_ = millis();
  }

  if (handleSelectionInput()) {
    return;
  }

  queueCoverThumbBakeIfIdle();

  if (pendingSilentIndexing) {
    const bool isRenderQueued = activityManager.isUpdateRequested() || RenderLock::peek();

    if (!isRenderQueued && !inputIsPending()) {
      pendingSilentIndexing = false;
      performDeferredSilentIndexing();
      return;
    }
  }

  if (automaticPageTurnActive) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm) ||
        mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      automaticPageTurnActive = false;
      // updates chapter title space to indicate page turn disabled
      requestUpdate();
      return;
    }

    if (!section) {
      requestUpdate();
      return;
    }

    // Skips page turn if renderingMutex is busy
    if (RenderLock::peek()) {
      lastPageTurnTime = millis();
      return;
    }

    if ((millis() - lastPageTurnTime) >= pageTurnDuration) {
      pageTurn(true);
      return;
    }
  }

#if ENABLE_READING_STATS
  if (completionPromptQueued) {
    completionPromptQueued = false;
    completionPromptShown = true;
    startActivityForResult(
        std::make_unique<ConfirmationActivity>(renderer, mappedInput, tr(STR_MARK_FINISHED_PROMPT_TITLE),
                                               tr(STR_MARK_FINISHED_PROMPT_BODY)),
        [this](const ActivityResult& result) {
          if (!result.isCancelled) {
            setBookCompleted(true);
          }
          requestUpdate();
        });
    return;
  }
#endif  // ENABLE_READING_STATS

  // Long-press Confirm: execute quick action instead of opening reader menu.
  if (SETTINGS.longPressMenuAction != CrossPointSettings::LONG_PRESS_MENU_ACTION::LONG_MENU_OFF &&
      mappedInput.wasReleased(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() >= CrossPointSettings::UI_LONG_PRESS_MS) {
    executeLongPressMenuAction();
    return;
  }

  // Enter reader menu activity.
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    const ChapterPosition position = chapterPosition();
    const int bookProgressPercent = bookPercentFor(position);
    startActivityForResult(
        std::make_unique<EpubReaderMenuActivity>(
            renderer, mappedInput, epub->getTitle(), position.displayPage(), position.totalPages, bookProgressPercent,
            SETTINGS.orientation, !currentPageFootnotes.empty(),
#if ENABLE_READING_STATS
            stats.isCompleted,
#else
            false,
#endif
            [this](uint8_t* buffer, const size_t bufferSize) { refreshReaderPreviewBuffer(buffer, bufferSize); }
#if ENABLE_BOOKMARKS
            ,
            BOOKMARKS.hasAnyBookmarks(),
            BOOKMARKS.hasBookmarkForPage(static_cast<uint16_t>(currentSpineIndex),
                                         (section && section->pageCount > 0)
                                             ? static_cast<float>(section->currentPage) / section->pageCount
                                             : 0.0f,
                                         section ? section->pageCount : 0)
#endif
                ),
        [this](const ActivityResult& result) {
          const auto& menu = std::get<MenuResult>(result.data);
#if ENABLE_TEXT_SELECTION
          pendingSelectionSnapshot = std::move(const_cast<ActivityResult&>(result).transferredPageSnapshot);
#endif
          applyOrientation(menu.orientation);
          if (!result.isCancelled) {
            onReaderMenuConfirm(static_cast<EpubReaderMenuActivity::MenuAction>(menu.action));
          }
        });
  }

  // Long press BACK (1s+) goes to file selection
  if (mappedInput.isPressed(MappedInputManager::Button::Back) && mappedInput.getHeldTime() >= ReaderUtils::GO_HOME_MS) {
    activityManager.goToFileBrowser(epub ? epub->getPath() : "");
    return;
  }

  // Short press BACK goes directly to home (or restores position if viewing footnote)
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) &&
      mappedInput.getHeldTime() < ReaderUtils::GO_HOME_MS) {
    if (footnoteDepth > 0) {
      restoreSavedPosition();
      return;
    }
    activityManager.goHome();
    return;
  }

  // Side button long-press: change font size (handled before page turn detection)
  if (SETTINGS.sideButtonLongPress == CrossPointSettings::SIDE_LONG_PRESS::SIDE_LONG_FONT_SIZE &&
      mappedInput.getHeldTime() > ReaderUtils::SKIP_HOLD_MS) {
    if (mappedInput.wasReleased(MappedInputManager::Button::PageForward)) {
      if (SETTINGS.fontSize < CrossPointSettings::FONT_SIZE_COUNT - 1) {
        {
          RenderLock lock(*this);
          SETTINGS.fontSize++;
          cacheCurrentSectionPosition();
          section.reset();
        }
        if (!SETTINGS.saveToFile()) {
          LOG_ERR("ERS", "Failed to save settings");
        }
        requestUpdate();
      }
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::PageBack)) {
      if (SETTINGS.fontSize > 0) {
        {
          RenderLock lock(*this);
          SETTINGS.fontSize--;
          cacheCurrentSectionPosition();
          section.reset();
        }
        if (!SETTINGS.saveToFile()) {
          LOG_ERR("ERS", "Failed to save settings");
        }
        requestUpdate();
      }
      return;
    }
  }

  if (executeLongPowerButtonAction()) {
    return;
  }
  if (executeShortPowerButtonAction()) {
    return;
  }
#if ENABLE_DOUBLE_TAP_ACTION
  if (executeDoubleTapAction()) {
    return;
  }
#endif

  auto dualConfirm = mappedInput.peekReaderDualSideConfirmRelease();
  auto action = static_cast<CrossPointSettings::LONG_PRESS_MENU_ACTION>(SETTINGS.longPressMenuAction);
  auto classification = ReaderUtils::classifyDualSideConfirmAction(dualConfirm, action);
  if (classification == ReaderUtils::DualSideConfirmClassification::DISPATCH_QUICK_ACTION) {
    mappedInput.consumeReaderDualSideConfirmRelease();
    executeLongPressMenuAction();
    return;
  }

  auto [prevTriggered, nextTriggered, fromSideBtn] = ReaderUtils::detectPageTurn(mappedInput);
  if (!prevTriggered && !nextTriggered) {
    return;
  }

  // At end of the book, forward button goes home and back button returns to last page
  if (currentSpineIndex > 0 && currentSpineIndex >= epub->getSpineItemsCount()) {
    if (nextTriggered) {
      onGoHome();
    } else {
      currentSpineIndex = epub->getSpineItemsCount() - 1;
      nextPageNumber = 0;
      pendingPageJump = std::numeric_limits<uint16_t>::max();
      requestUpdate();
    }
    return;
  }

  const bool longPress = mappedInput.getHeldTime() > ReaderUtils::SKIP_HOLD_MS;

  // Don't skip chapter after screenshot (physical combo; no-op in simulator)
#ifndef SIMULATOR
  if (gpio.peekReleased(HalGPIO::BTN_POWER) && gpio.peekReleased(HalGPIO::BTN_DOWN)) {
    return;
  }
#endif

  const bool chapterSkip =
      fromSideBtn ? SETTINGS.sideButtonLongPress == CrossPointSettings::SIDE_LONG_PRESS::SIDE_LONG_CHAPTER_SKIP
                  : SETTINGS.longPressButtonBehavior == SETTINGS.CHAPTER_SKIP;
  if (longPress && chapterSkip) {
    // We don't want to delete the section mid-render, so grab the semaphore
    lastPageTurnTime = millis();
    {
      RenderLock lock(*this);
      nextPageNumber = 0;
      if (nextTriggered) {
        currentSpineIndex++;
      } else if (currentSpineIndex > 0) {
        currentSpineIndex--;
      }
      section.reset();
    }
    requestUpdate();
    return;
  }

  if (longPress && !fromSideBtn && SETTINGS.longPressButtonBehavior == SETTINGS.ORIENTATION_CHANGE) {
    const uint8_t newOrientation =
        nextTriggered ? (SETTINGS.orientation - 1 + SETTINGS.ORIENTATION_COUNT) % SETTINGS.ORIENTATION_COUNT
                      : (SETTINGS.orientation + 1) % SETTINGS.ORIENTATION_COUNT;
    applyOrientation(newOrientation);
    requestUpdate();
    return;
  }

  // No current section, attempt to rerender the book
  if (!section) {
    requestUpdate();
    return;
  }

  if (prevTriggered) {
    pageTurn(false);
  } else {
    pageTurn(true);
  }
}

void EpubReaderActivity::queueCoverThumbBakeIfIdle() {
  if (!pendingCoverThumbBake_ || !epub || millis() - lastReaderInputMs_ < kCoverThumbBakeIdleMs ||
      activityManager.isUpdateRequested() || RenderLock::peek()) {
    return;
  }
  pendingCoverThumbBake_ = false;

  if (cover_bake::hasAllThumbs(*epub)) {
    return;
  }
  coverthumbs::Size sizes[8] = {};
  const int count = cover_bake::thumbSizes(sizes, 8);

  // Inline on the main loop under the RenderLock: nothing else can inflate while the
  // bake runs, so it reuses the book's reserved window instead of needing a private
  // 32 KB fallback. A background task (the old design) raced the reader's own
  // chapter inflate, which is why it had to demand 64 KB contiguous and never ran.
  RenderLock lock(*this);
  const CoverThumbMemory snapshot{ESP.getFreeHeap(), ESP.getMaxAllocHeap(), InflateReader::hasSharedWindow()};
  if (!CoverThumbHeapPolicy::canBakeInline(snapshot)) {
    LOG_ERR("THUMB", "Cover thumbnail bake skipped: free=%u largest=%u window=%d", snapshot.freeHeap,
            snapshot.largestBlock, snapshot.inflateWindowReserved ? 1 : 0);
    return;
  }
  Epub::ThumbSize epubSizes[8] = {};
  const int epubCount = copyCoverThumbSizesForEpub(sizes, count, epubSizes, 8);
  const bool success = epub->generateThumbBmps(epubSizes, epubCount);
  cover_bake::markFailed(*epub, !success);
  LOG_INF("THUMB", "Cover thumbnail bake %s for %s", success ? "completed" : "failed", epub->getPath().c_str());
}

void EpubReaderActivity::reclaimAfterIndexPressure() {
  // cppcheck-suppress knownConditionTrueFalse
  if (!core::HeapReclaimRegistry::empty()) {
    core::HeapReclaimRegistry::releaseAll();
  }
  if (epub) {
    CssParser* css = epub->getCssParser();
    // Resident-only rules (partial parse, never cached) cannot be reloaded.
    if (css && css->hasCache()) {
      css->releaseMemory();
    }
  }
  pendingCoverThumbBake_ = false;
  // keepWifi=true so the server objects go but the radio teardown (and its idle
  // reclaim wait) is releaseRadioForReader's; On-Charge's own stop(false) powers the
  // radio off with no wait, which hid it from that function.
  BackgroundWebServer::getInstance().stop(/*keepWifi=*/true);
  BackgroundWifiCoordinator::getInstance().releaseRadioForReader();
}

bool EpubReaderActivity::persistOrientationSelection(const uint8_t orientation) {
  if (SETTINGS.orientation == orientation) {
    return true;
  }

  const uint8_t previousOrientation = SETTINGS.orientation;
  SETTINGS.orientation = orientation;
  if (SETTINGS.saveToFile()) {
    return true;
  }

  SETTINGS.orientation = previousOrientation;
  LOG_WRN("EPUB", "Failed to persist orientation setting to SD card");
  return false;
}

// Translate an absolute percent into a spine index plus a normalized position
// within that spine so we can jump after the section is loaded.
void EpubReaderActivity::jumpToPercent(int percent) {
  if (!epub) {
    return;
  }

  // BookMetadataCache uses a shared seek-based HalFile for spine metadata lookups.
  // Hold the render/file mutex for the full jump calculation so menu-driven jumps
  // cannot race render/status-bar reads of the same cache file.
  RenderLock lock(*this);

  const size_t bookSize = epub->getBookSize();
  if (bookSize == 0) {
    return;
  }

  // Normalize input to 0-100 to avoid invalid jumps.
  percent = clampPercent(percent);

  // Convert percent into a byte-like absolute position across the spine sizes.
  // Use an overflow-safe computation: (bookSize / 100) * percent + (bookSize % 100) * percent / 100
  size_t targetSize =
      (bookSize / 100) * static_cast<size_t>(percent) + (bookSize % 100) * static_cast<size_t>(percent) / 100;
  if (percent >= 100) {
    // Ensure the final percent lands inside the last spine item.
    targetSize = bookSize - 1;
  }

  const int spineCount = epub->getSpineItemsCount();
  if (spineCount == 0) {
    return;
  }

  int targetSpineIndex = spineCount - 1;
  size_t prevCumulative = 0;

  const int found = epub->getSpineIndexForSize(targetSize);
  if (found >= 0) {
    targetSpineIndex = found;
    prevCumulative = (found > 0) ? epub->getCumulativeSpineItemSize(found - 1) : 0;
  }

  const size_t cumulative = epub->getCumulativeSpineItemSize(targetSpineIndex);
  const size_t spineSize = (cumulative > prevCumulative) ? (cumulative - prevCumulative) : 0;
  // Store a normalized position within the spine so it can be applied once loaded.
  pendingSpineProgress =
      (spineSize == 0) ? 0.0f : static_cast<float>(targetSize - prevCumulative) / static_cast<float>(spineSize);
  if (pendingSpineProgress < 0.0f) {
    pendingSpineProgress = 0.0f;
  } else if (pendingSpineProgress > 1.0f) {
    pendingSpineProgress = 1.0f;
  }

  currentSpineIndex = targetSpineIndex;
  nextPageNumber = 0;
  pendingPercentJump = true;
  section.reset();
  requestUpdate();  // Paint the existing cache-building placeholder before rebuilding the section.
}

void EpubReaderActivity::rememberCurrentContentOffset() {
  cachedVisibleTextOffset.reset();
  if (section && section->currentPage >= 0 && section->currentPage < section->pageCount) {
    cachedVisibleTextOffset = section->getVisibleTextOffsetForPage(static_cast<uint16_t>(section->currentPage));
  }
}

void EpubReaderActivity::cacheCurrentSectionPosition() {
  if (section) {
    rememberCurrentContentOffset();
    cachedSpineIndex = currentSpineIndex;
    cachedChapterTotalPageCount = section->pageCount;
    cachedChapterPageNumber = section->currentPage;
    nextPageNumber = section->currentPage;
  }
}

void EpubReaderActivity::reindexCurrentSection() {
  if (!SETTINGS.saveToFile()) {
    LOG_ERR("ERS", "Failed to save settings");
  }
  {
    RenderLock lock(*this);
    renderer.clearScreen();
    GUI.drawPopup(renderer, tr(STR_INDEXING));
    cacheCurrentSectionPosition();
    section.reset();
  }
  requestUpdate();
}

void EpubReaderActivity::refreshReaderPreviewBuffer(uint8_t* dest, const size_t size) {
  if (dest == nullptr || size < renderer.getBufferSize()) {
    return;
  }

  {
    RenderLock lock(*this);
    cacheCurrentSectionPosition();
    section.reset();
  }

  heapguard::logState("preview refresh start");
  previewRenderOnly = true;
  {
    RenderLock lock(*this);
    render(std::move(lock));
  }
  previewRenderOnly = false;
  heapguard::logState("preview refresh end");

  memcpy(dest, renderer.getFrameBuffer(), renderer.getBufferSize());
}

void EpubReaderActivity::executeReaderQuickAction(CrossPointSettings::LONG_PRESS_MENU_ACTION action) {
  using S = CrossPointSettings;
  switch (action) {
    case S::LONG_MENU_SLEEP:
      enterDeepSleep();
      break;
    case S::LONG_MENU_CHANGE_FONT:
      SETTINGS.fontFamily = (SETTINGS.fontFamily + 1) % S::FONT_FAMILY_COUNT;
      SETTINGS.sdFontFamilyName[0] = '\0';
      reindexCurrentSection();
      break;
    case S::LONG_MENU_REFRESH_SCREEN:
      pagesUntilFullRefresh = 1;
      requestUpdate();
      break;
    case S::LONG_MENU_SYNC_PROGRESS:
      onReaderMenuConfirm(EpubReaderMenuActivity::MenuAction::SYNC);
      break;
    case S::LONG_MENU_SCREENSHOT:
      onReaderMenuConfirm(EpubReaderMenuActivity::MenuAction::SCREENSHOT);
      break;
    case S::LONG_MENU_CYCLE_PAGE_TURN:
      // Toggle auto page turn on/off; more granular cycling requires PAGE_TURN_INTERVALS (Phase 4 follow-up)
      if (automaticPageTurnActive) {
        setAutoPageTurnIntervalSeconds(0);
      } else {
        setAutoPageTurnIntervalSeconds(DEFAULT_AUTO_PAGE_TURN_INTERVAL_S);
      }
      requestUpdate();
      break;
    case S::LONG_MENU_FILE_TRANSFER:
      openFileTransfer();
      break;
#if ENABLE_TEXT_SELECTION
    case S::LONG_MENU_TEXT_SELECT:
      tryCaptureSelectionSnapshotFromFramebuffer();
      enterSelectionMode({});
      break;
#endif
#if ENABLE_READING_STATS
    case S::LONG_MENU_READING_STATS: {
      BookReadingStats displayStats = stats;
      displayStats.totalReadingSeconds += static_cast<uint32_t>((millis() - sessionStartMs) / 1000UL);
      startActivityForResult(
          std::make_unique<BookStatsActivity>(renderer, mappedInput, epub->getTitle(), displayStats, globalStats),
          [this](const ActivityResult&) { requestUpdate(); });
      break;
    }
    case S::LONG_MENU_MARK_FINISHED:
      setBookCompleted(!stats.isCompleted);
      requestUpdate();
      break;
#endif  // ENABLE_READING_STATS
    case S::LONG_MENU_TOGGLE_GUIDE_DOTS:
#if ENABLE_GUIDE_DOTS
      SETTINGS.guideReadingEnabled ^= 1;
      reindexCurrentSection();
#endif
      break;
    case S::LONG_MENU_TOGGLE_BIONIC:
#if ENABLE_FOCUS_READING
      SETTINGS.focusReadingEnabled ^= 1;
      reindexCurrentSection();
#endif
      break;
    case S::LONG_MENU_TOGGLE_BOOKMARK:
#if ENABLE_BOOKMARKS
      onReaderMenuConfirm(EpubReaderMenuActivity::MenuAction::BOOKMARK_TOGGLE);
#endif
      break;
    case S::LONG_MENU_TOGGLE_DARK_MODE:
      SETTINGS.toggleReaderDarkMode();
      if (!SETTINGS.saveToFile()) {
        LOG_ERR("ERS", "Failed to save settings");
      }
      activityManager.applyEffectiveDarkMode();
      requestUpdate();
      break;
    case S::LONG_MENU_FOOTNOTES:
      if (footnoteDepth > 0) {
        restoreSavedPosition();
      } else {
        onReaderMenuConfirm(EpubReaderMenuActivity::MenuAction::FOOTNOTES);
      }
      break;
    case S::LONG_MENU_OFF:
    default:
      break;
  }
}

void EpubReaderActivity::executeLongPressMenuAction() {
  executeReaderQuickAction(static_cast<CrossPointSettings::LONG_PRESS_MENU_ACTION>(SETTINGS.longPressMenuAction));
}

bool EpubReaderActivity::executeShortPowerButtonAction() {
  if (!mappedInput.wasReleased(MappedInputManager::Button::Power) ||
      mappedInput.getHeldTime() >= SETTINGS.getPowerButtonLongPressDuration()) {
    return false;
  }
  using S = CrossPointSettings;
  switch (SETTINGS.shortPwrBtn) {
    case S::FOOTNOTES:
      // Quick access to the current page's footnotes (upstream #1658)
      if (!currentPageFootnotes.empty()) {
        onReaderMenuConfirm(EpubReaderMenuActivity::MenuAction::FOOTNOTES);
      }
      return true;
    case S::TOGGLE_FONT:
      executeReaderQuickAction(S::LONG_MENU_CHANGE_FONT);
      return true;
    case S::TOGGLE_GUIDE_DOTS:
      executeReaderQuickAction(S::LONG_MENU_TOGGLE_GUIDE_DOTS);
      return true;
    case S::TOGGLE_BIONIC_READING:
      executeReaderQuickAction(S::LONG_MENU_TOGGLE_BIONIC);
      return true;
    case S::TOGGLE_BOOKMARK:
      executeReaderQuickAction(S::LONG_MENU_TOGGLE_BOOKMARK);
      return true;
    case S::SYNC_PROGRESS:
      executeReaderQuickAction(S::LONG_MENU_SYNC_PROGRESS);
      return true;
#if ENABLE_READING_STATS
    case S::MARK_FINISHED:
      executeReaderQuickAction(S::LONG_MENU_MARK_FINISHED);
      return true;
    case S::READING_STATS:
      executeReaderQuickAction(S::LONG_MENU_READING_STATS);
      return true;
#endif  // ENABLE_READING_STATS
    case S::SCREENSHOT:
      executeReaderQuickAction(S::LONG_MENU_SCREENSHOT);
      return true;
    case S::CYCLE_PAGE_TURN:
      executeReaderQuickAction(S::LONG_MENU_CYCLE_PAGE_TURN);
      return true;
    case S::FILE_TRANSFER:
      executeReaderQuickAction(S::LONG_MENU_FILE_TRANSFER);
      return true;
    case S::TOGGLE_DARK_MODE:
      executeReaderQuickAction(S::LONG_MENU_TOGGLE_DARK_MODE);
      return true;
    default:
      return false;
  }
}

bool EpubReaderActivity::executeLongPowerButtonAction() {
  if (!mappedInput.wasReleased(MappedInputManager::Button::Power) ||
      mappedInput.getHeldTime() < SETTINGS.getPowerButtonLongPressDuration()) {
    return false;
  }
  using S = CrossPointSettings;
  switch (SETTINGS.longPwrBtn) {
    case S::SLEEP:
      enterDeepSleep();
      return true;
    case S::TOGGLE_FONT:
      executeReaderQuickAction(S::LONG_MENU_CHANGE_FONT);
      return true;
    case S::TOGGLE_GUIDE_DOTS:
      executeReaderQuickAction(S::LONG_MENU_TOGGLE_GUIDE_DOTS);
      return true;
    case S::TOGGLE_BIONIC_READING:
      executeReaderQuickAction(S::LONG_MENU_TOGGLE_BIONIC);
      return true;
    case S::TOGGLE_BOOKMARK:
      executeReaderQuickAction(S::LONG_MENU_TOGGLE_BOOKMARK);
      return true;
    case S::SYNC_PROGRESS:
      executeReaderQuickAction(S::LONG_MENU_SYNC_PROGRESS);
      return true;
#if ENABLE_READING_STATS
    case S::MARK_FINISHED:
      executeReaderQuickAction(S::LONG_MENU_MARK_FINISHED);
      return true;
    case S::READING_STATS:
      executeReaderQuickAction(S::LONG_MENU_READING_STATS);
      return true;
#endif  // ENABLE_READING_STATS
    case S::SCREENSHOT:
      executeReaderQuickAction(S::LONG_MENU_SCREENSHOT);
      return true;
    case S::CYCLE_PAGE_TURN:
      executeReaderQuickAction(S::LONG_MENU_CYCLE_PAGE_TURN);
      return true;
    case S::FILE_TRANSFER:
      executeReaderQuickAction(S::LONG_MENU_FILE_TRANSFER);
      return true;
    case S::TOGGLE_DARK_MODE:
      executeReaderQuickAction(S::LONG_MENU_TOGGLE_DARK_MODE);
      return true;
    default:
      return false;
  }
}

#if ENABLE_DOUBLE_TAP_ACTION
bool EpubReaderActivity::executeDoubleTapAction() {
  using S = CrossPointSettings;
  const auto dtAction = static_cast<S::SHORT_PWRBTN>(SETTINGS.doubleTapPwrBtn);
  // FORCE_REFRESH and SLEEP are handled globally in main.cpp before the activity loop.
  if (dtAction == S::FORCE_REFRESH || dtAction == S::SLEEP) return false;
  if (!mappedInput.consumePowerDoubleTap()) return false;
  switch (dtAction) {
    case S::TOGGLE_FONT:
      executeReaderQuickAction(S::LONG_MENU_CHANGE_FONT);
      return true;
    case S::TOGGLE_GUIDE_DOTS:
      executeReaderQuickAction(S::LONG_MENU_TOGGLE_GUIDE_DOTS);
      return true;
    case S::TOGGLE_BIONIC_READING:
      executeReaderQuickAction(S::LONG_MENU_TOGGLE_BIONIC);
      return true;
    case S::TOGGLE_BOOKMARK:
      executeReaderQuickAction(S::LONG_MENU_TOGGLE_BOOKMARK);
      return true;
    case S::SYNC_PROGRESS:
      executeReaderQuickAction(S::LONG_MENU_SYNC_PROGRESS);
      return true;
#if ENABLE_READING_STATS
    case S::MARK_FINISHED:
      executeReaderQuickAction(S::LONG_MENU_MARK_FINISHED);
      return true;
    case S::READING_STATS:
      executeReaderQuickAction(S::LONG_MENU_READING_STATS);
      return true;
#endif
    case S::SCREENSHOT:
      executeReaderQuickAction(S::LONG_MENU_SCREENSHOT);
      return true;
    case S::CYCLE_PAGE_TURN:
      executeReaderQuickAction(S::LONG_MENU_CYCLE_PAGE_TURN);
      return true;
    case S::FILE_TRANSFER:
      executeReaderQuickAction(S::LONG_MENU_FILE_TRANSFER);
      return true;
    case S::TOGGLE_DARK_MODE:
      executeReaderQuickAction(S::LONG_MENU_TOGGLE_DARK_MODE);
      return true;
    default:
      return false;
  }
}
#endif

void EpubReaderActivity::openFileTransfer() {
  if (epub && section) {
    saveProgress(currentSpineIndex, section->currentPage, section->pageCount);
  }
  activityManager.goToFileTransfer(epub ? epub->getPath() : std::string{});
}

#if ENABLE_ANNOTATIONS || ENABLE_BOOKMARKS
void EpubReaderActivity::exportCurrentBookHighlights() {
  highlight_export::BookExport book;
  book.title = epub->getTitle();
  book.author = epub->getAuthor();
  book.path = epub->getPath();
#if ENABLE_ANNOTATIONS
  book.highlights = &ANNOTATIONS.all();
#endif
#if ENABLE_BOOKMARKS
  book.bookmarks = &BOOKMARKS.getBookmarks();
#endif

  if (!highlight_export::hasContent(book)) {
    GUI.drawPopup(renderer, tr(STR_EXPORT_EMPTY));
    renderer.displayBuffer();
    delay(1200);
    requestUpdate();
    return;
  }

  const auto format = static_cast<highlight_export::Format>(SETTINGS.highlightExportFormat);
  std::string path;
  const auto status = highlight_export::exportBook(format, book, path);
  StrId resultMsg = StrId::STR_EXPORT_FAILED;
  if (status == highlight_export::ExportStatus::Ok) {
    resultMsg = StrId::STR_EXPORT_DONE;
  } else if (status == highlight_export::ExportStatus::SidecarNotOurs) {
    resultMsg = StrId::STR_EXPORT_SIDECAR_EXISTS;
  }
  GUI.drawPopup(renderer, I18N.get(resultMsg));
  renderer.displayBuffer();
  delay(1200);
  requestUpdate();
}
#endif  // ENABLE_ANNOTATIONS || ENABLE_BOOKMARKS

void EpubReaderActivity::onReaderMenuConfirm(EpubReaderMenuActivity::MenuAction action) {
  auto progressChangeResultHandler = [this](const ActivityResult& result) {
    if (!result.isCancelled) {
      const auto& sync = std::get<ProgressChangeResult>(result.data);
      if (currentSpineIndex != sync.spineIndex || (section && section->currentPage != sync.page)) {
        RenderLock lock(*this);
        currentSpineIndex = sync.spineIndex;
        nextPageNumber = sync.page;
        section.reset();
      }
    }
  };

  switch (action) {
#if ENABLE_TEXT_SELECTION
    case EpubReaderMenuActivity::MenuAction::SELECT_TEXT:
      enterSelectionMode(std::move(pendingSelectionSnapshot));
      pendingSelectionSnapshot.reset();
      break;
#endif
    case EpubReaderMenuActivity::MenuAction::SELECT_CHAPTER: {
      const int spineIdx = currentSpineIndex;
      const int currentPage = section ? section->currentPage : 0;
      const int totalPages = section ? section->pageCount : 0;
      const std::string path = epub->getPath();
      const int currentTocIndex = section ? section->getTocIndexForPage(section->currentPage)
                                          : (epub ? epub->getTocIndexForSpineIndex(spineIdx) : 0);
      {
        RenderLock lock(*this);
        cacheCurrentSectionPosition();
        section.reset();
      }
      startActivityForResult(std::make_unique<EpubReaderChapterSelectionActivity>(
                                 renderer, mappedInput, epub, path, spineIdx, currentPage, totalPages, currentTocIndex),
                             [this](const ActivityResult& result) {
                               if (result.isCancelled) {
                                 requestUpdate();
                                 return;
                               }
                               const auto& chapter = std::get<ChapterResult>(result.data);
                               const bool spineChanged = currentSpineIndex != chapter.spineIndex;
                               if (spineChanged || !chapter.anchor.empty()) {
                                 RenderLock lock(*this);
                                 currentSpineIndex = chapter.spineIndex;
                                 nextPageNumber = 0;
                                 pendingAnchor = chapter.anchor;
                                 section.reset();
                               }
                               requestUpdate();
                             });
      break;
    }
    case EpubReaderMenuActivity::MenuAction::FOOTNOTES: {
      startActivityForResult(std::make_unique<EpubReaderFootnotesActivity>(renderer, mappedInput, currentPageFootnotes),
                             [this](const ActivityResult& result) {
                               if (!result.isCancelled) {
                                 const auto& footnoteResult = std::get<FootnoteResult>(result.data);
                                 navigateToHref(footnoteResult.href, true);
                               }
                               requestUpdate();
                             });
      break;
    }
    case EpubReaderMenuActivity::MenuAction::GO_TO_PERCENT: {
      const int initialPercent = bookPercentFor(chapterPosition());
      startActivityForResult(
          std::make_unique<EpubReaderPercentSelectionActivity>(renderer, mappedInput, initialPercent),
          [this](const ActivityResult& result) {
            if (!result.isCancelled) {
              jumpToPercent(std::get<PercentResult>(result.data).percent);
            }
          });
      break;
    }
    case EpubReaderMenuActivity::MenuAction::AUTO_PAGE_TURN:
      startActivityForResult(
          std::make_unique<IntervalSelectionActivity>(
              renderer, mappedInput, "AutoPageTurnInterval", StrId::STR_AUTO_TURN_PAGES_PER_MIN,
              StrId::STR_AUTO_TURN_STEP_HINT, getAutoPageTurnIntervalSeconds(), MIN_AUTO_PAGE_TURN_INTERVAL_S,
              MAX_AUTO_PAGE_TURN_INTERVAL_S, 1, 5, StrId::STR_NONE_OPT, true, true),
          [this](const ActivityResult& result) {
            if (!result.isCancelled) {
              setAutoPageTurnIntervalSeconds(static_cast<uint16_t>(std::get<IntervalResult>(result.data).value));
            }
            requestUpdate();
          });
      break;
    case EpubReaderMenuActivity::MenuAction::ROTATE_SCREEN:
      break;
    case EpubReaderMenuActivity::MenuAction::DISPLAY_QR: {
      if (section && section->currentPage >= 0 && section->currentPage < section->pageCount) {
        std::string fullText = section->getTextFromSectionFile();
        if (!fullText.empty()) {
          startActivityForResult(std::make_unique<QrDisplayActivity>(renderer, mappedInput, fullText),
                                 [this](const ActivityResult& result) {});
          break;
        }
      }
      // If no text or page loading failed, just close menu
      requestUpdate();
      break;
    }
#if ENABLE_DICTIONARY
    case EpubReaderMenuActivity::MenuAction::DICTIONARY: {
      if (section && section->currentPage >= 0 && section->currentPage < section->pageCount) {
        auto p = section->loadPageFromSectionFile();
        if (p) {
          std::string firstWords;
          int wordCount = 0;
          for (const auto& el : p->elements) {
            if (el->getTag() == TAG_PageLine) {
              const auto& line = static_cast<const PageLine&>(*el);
              if (line.getBlock()) {
                for (const auto& w : line.getBlock()->getWords()) {
                  if (!firstWords.empty()) firstWords += " ";
                  firstWords += w;
                  if (++wordCount >= 10) break;
                }
              }
            }
            if (wordCount >= 10) break;
          }
          if (!firstWords.empty()) {
            startActivityForResult(
                std::make_unique<DictionaryActivity>(renderer, mappedInput, firstWords, epub->getTitle()),
                [](const ActivityResult&) {});
            break;
          }
          LOG_WRN("EPUB", "DICTIONARY: no text found on current page");
        }
      }
      requestUpdate();
      break;
    }
#endif
    case EpubReaderMenuActivity::MenuAction::ADD_TO_ANKI:
      break;
    case EpubReaderMenuActivity::MenuAction::GO_HOME: {
      activityManager.goHome();
      return;
    }
    case EpubReaderMenuActivity::MenuAction::DELETE_CACHE: {
      {
        RenderLock lock(*this);
        if (epub && section) {
          uint16_t backupSpine = currentSpineIndex;
          uint16_t backupPage = section->currentPage;
          uint16_t backupPageCount = section->pageCount;
          section.reset();
          epub->clearCache();
          epub->setupCacheDir();
          if (!saveProgress(backupSpine, backupPage, backupPageCount)) {
            LOG_ERR("ERS", "Failed to save progress before cache clear");
          }
        }
      }
      activityManager.goHome();
      return;
    }
#if ENABLE_READING_STATS
    case EpubReaderMenuActivity::MenuAction::TOGGLE_COMPLETED: {
      setBookCompleted(!stats.isCompleted);
      requestUpdate();
      break;
    }
#endif  // ENABLE_READING_STATS
    case EpubReaderMenuActivity::MenuAction::SCREENSHOT: {
      {
        RenderLock lock(*this);
        pendingScreenshot = true;
      }
      requestUpdate();
      break;
    }
#if ENABLE_BOOKMARKS
    case EpubReaderMenuActivity::MenuAction::BOOKMARK_TOGGLE: {
      if (!section) {
        requestUpdate();
        break;
      }
      const float pageProgress =
          (section->pageCount > 0) ? static_cast<float>(section->currentPage) / section->pageCount : 0.0f;
      const auto spineIdx = static_cast<uint16_t>(currentSpineIndex);
      if (BOOKMARKS.hasBookmarkForPage(spineIdx, pageProgress, section->pageCount)) {
        BOOKMARKS.removeBookmarkForPage(spineIdx, pageProgress, section->pageCount);
        bookmarkFeedbackType = BookmarkFeedbackType::Removed;
      } else {
        char chapterTitle[BOOKMARK_CHAPTER_TITLE_MAX] = {};
        const int tocIdx = epub->getTocIndexForSpineIndex(currentSpineIndex);
        if (tocIdx >= 0) {
          snprintf(chapterTitle, sizeof(chapterTitle), "%s", epub->getTocItem(tocIdx).title.c_str());
        }
        const auto addResult = BOOKMARKS.addBookmark(spineIdx, pageProgress, section->pageCount, chapterTitle);
        if (addResult == BookmarkStore::AddResult::LimitReached) {
          bookmarkFeedbackType = BookmarkFeedbackType::LimitReached;
        } else {
          bookmarkFeedbackType = BookmarkFeedbackType::Added;
        }
      }
      bookmarkFeedbackShowTime = millis();
      pendingBookmarkFeedback = true;
      requestUpdate();
      break;
    }
    case EpubReaderMenuActivity::MenuAction::VIEW_BOOKMARKS: {
      startActivityForResult(
          std::make_unique<EpubReaderBookmarkListActivity>(renderer, mappedInput, BOOKMARKS.getBookmarks()),
          [this](const ActivityResult& result) {
            if (!result.isCancelled) {
              const auto& bm = std::get<BookmarkResult>(result.data);
              RenderLock lock(*this);
              currentSpineIndex = bm.spineIndex;
              pendingSpineProgress = bm.progress;
              pendingPercentJump = true;
              nextPageNumber = 0;
              section.reset();
            } else {
              requestUpdate();
            }
          });
      break;
    }
    case EpubReaderMenuActivity::MenuAction::DELETE_BOOKMARKS: {
      startActivityForResult(std::make_unique<ConfirmationActivity>(renderer, mappedInput, tr(STR_DELETE_BOOKMARKS),
                                                                    epub ? epub->getTitle() : std::string{}),
                             [this](const ActivityResult& result) {
                               if (!result.isCancelled) {
                                 BOOKMARKS.clearAll();
                               }
                               requestUpdate();
                             });
      break;
    }
#endif  // ENABLE_BOOKMARKS
#if ENABLE_ANNOTATIONS
    case EpubReaderMenuActivity::MenuAction::VIEW_HIGHLIGHTS: {
      startActivityForResult(std::make_unique<EpubReaderHighlightListActivity>(renderer, mappedInput),
                             [this](const ActivityResult& result) {
                               if (!result.isCancelled) {
                                 const auto& highlight = std::get<ProgressChangeResult>(result.data);
                                 RenderLock lock(*this);
                                 currentSpineIndex = highlight.spineIndex;
                                 pendingPageJump = static_cast<uint16_t>(highlight.page);
                                 nextPageNumber = 0;
                                 section.reset();
                               } else {
                                 requestUpdate();
                               }
                             });
      break;
    }
#endif  // ENABLE_ANNOTATIONS
#if ENABLE_ANNOTATIONS || ENABLE_BOOKMARKS
    case EpubReaderMenuActivity::MenuAction::EXPORT_HIGHLIGHTS:
      exportCurrentBookHighlights();
      break;
#endif
    case EpubReaderMenuActivity::MenuAction::READER_SETTINGS_CHANGED:
      reindexCurrentSection();
      break;
    case EpubReaderMenuActivity::MenuAction::SYNC:
      launchKOReaderSync();
      break;
  }
}

CrossPointPosition EpubReaderActivity::currentSyncPosition() const {
  const int currentPage = section ? section->currentPage : nextPageNumber;
  const int totalPages = section ? section->pageCount : cachedChapterTotalPageCount;
  CrossPointPosition position = {currentSpineIndex, currentPage, totalPages};
  position.hasResolvedSpineIndex = true;
  position.hasMappedPage = true;
  if (section && currentPage >= 0 && currentPage < section->pageCount) {
    if (const auto offset = section->getVisibleTextOffsetForPage(static_cast<uint16_t>(currentPage))) {
      position.visibleTextOffset = *offset;
      position.hasVisibleTextOffset = true;
    }
    const uint16_t paragraphPage =
        currentPage > 0 ? static_cast<uint16_t>(currentPage - 1) : static_cast<uint16_t>(currentPage);
    if (const auto paragraphIndex = section->getParagraphIndexForPage(paragraphPage)) {
      position.paragraphIndex = *paragraphIndex;
      position.hasParagraphIndex = true;
    }
  }
  return position;
}

void EpubReaderActivity::persistRenderedPosition() {
  if (currentSpineIndex == lastSavedSpineIndex && section->currentPage == lastSavedPage) {
    return;
  }
  // The first save of a visit records where the book opened; any later one is a move.
  if (lastSavedSpineIndex >= 0) {
    positionMovedThisVisit = true;
  }
  saveProgress(currentSpineIndex, section->currentPage, section->pageCount);
  lastSavedSpineIndex = currentSpineIndex;
  lastSavedPage = section->currentPage;
}

void EpubReaderActivity::queueKOReaderPushOnClose() {
#if ENABLE_INTEGRATIONS && ENABLE_KOREADER_SYNC
  if (!positionMovedThisVisit || !epub || !KOREADER_STORE.hasCredentials()) {
    return;
  }
  const SavedProgressPosition koPosition = ProgressMapper::toSavedProgress(epub, currentSyncPosition());
  if (koPosition.xpath.empty()) {
    LOG_ERR("KOSync", "No XPath for the closing position; not queuing a push");
    return;
  }
  KOReaderPendingProgress record;
  record.document = KOREADER_STORE.getMatchMethod() == DocumentMatchMethod::FILENAME
                        ? KOReaderDocumentId::calculateFromFilename(epub->getPath())
                        : KOReaderDocumentId::calculate(epub->getPath());
  if (record.document.empty()) {
    LOG_ERR("KOSync", "Could not hash the book; not queuing a push");
    return;
  }
  record.xpath = koPosition.xpath;
  record.percentage = koPosition.percentage;
  kosync_pending::queue(std::move(record));
#endif
}

bool EpubReaderActivity::launchKOReaderSync() {
  if (!KOREADER_STORE.hasCredentials()) return false;  // no-op: nothing to launch

  const int currentPage = section ? section->currentPage : nextPageNumber;
  const int totalPages = section ? section->pageCount : cachedChapterTotalPageCount;

  // Pre-compute local KO position and chapter name while Epub is still in RAM.
  const CrossPointPosition localPos = currentSyncPosition();
  SavedProgressPosition localKoPos = ProgressMapper::toSavedProgress(epub, localPos);
  const int tocIdx = epub->getTocIndexForSpineIndex(currentSpineIndex);
  std::string localChapterName = (tocIdx >= 0) ? epub->getTocItem(tocIdx).title : "";
  const std::string savedEpubPath = epub->getPath();

  // Persist current position so the reader resumes at the right page on return.
  // goToReader() depends on this file, so abort the sync if the write fails.
  if (!saveProgress(currentSpineIndex, currentPage, totalPages)) {
    LOG_ERR("KOSync", "Aborting sync because current progress could not be saved");
    pendingSyncSaveError = true;
    requestUpdate();
    return true;
  }
  if (footnoteDepth > 0) {
    saveLinkStack();
  }

#if ENABLE_READING_STATS
  // Close the reading session here: onExit() gates endSession() on `epub`, and
  // we are about to release it, so leaving this to onExit() silently discarded
  // the session's reading time on every sync.
  ReadingStatsStore::getInstance().endSession();
#endif

  // Release Epub and Section to free ~65KB RAM for the TLS handshake.
  LOG_DBG("KOSync", "Releasing epub for sync (heap before: %u)", (unsigned)ESP.getFreeHeap());
  {
    RenderLock lock(*this);
    if (section) {
      nextPageNumber = section->currentPage;
    }
    section.reset();
    epub.reset();
  }
  LOG_DBG("KOSync", "Epub released (heap after: %u)", (unsigned)ESP.getFreeHeap());

  activityManager.replaceActivity(std::make_unique<KOReaderSyncActivity>(
      renderer, mappedInput, savedEpubPath, localPos, std::move(localKoPos), std::move(localChapterName)));
  return true;  // acted: launched the sync activity
}

void EpubReaderActivity::applyOrientation(const uint8_t orientation) {
  // No-op if the selected orientation matches current settings.
  if (SETTINGS.orientation == orientation) {
    return;
  }

  // Preserve current reading position so we can restore after reflow.
  {
    RenderLock lock(*this);
    cacheCurrentSectionPosition();

    // Persist the selection so the reader keeps the new orientation on next launch.
    if (!persistOrientationSelection(orientation)) {
      return;
    }

    // Update renderer orientation to match the new logical coordinate system.
    ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);

    // Reset section to force re-layout in the new orientation.
#if ENABLE_TEXT_SELECTION
    invalidateSelectionPageIndex();
#endif
    section.reset();
  }
}

uint16_t EpubReaderActivity::getAutoPageTurnIntervalSeconds() const {
  const uint16_t seconds = static_cast<uint16_t>(pageTurnDuration / 1000UL);
  if (seconds == 0) {
    return DEFAULT_AUTO_PAGE_TURN_INTERVAL_S;
  }
  return clampAutoPageTurnIntervalSeconds(seconds);
}

void EpubReaderActivity::setAutoPageTurnIntervalSeconds(uint16_t seconds) {
  if (seconds == 0) {
    automaticPageTurnActive = false;
    return;
  }

  seconds = clampAutoPageTurnIntervalSeconds(seconds);
  lastPageTurnTime = millis();
  pageTurnDuration = static_cast<unsigned long>(seconds) * 1000UL;
  automaticPageTurnActive = true;

  RenderLock lock(*this);
  cacheCurrentSectionPosition();
  section.reset();
}

void EpubReaderActivity::pageTurn(bool isForwardTurn) {
  if (isForwardTurn) {
    if (section->currentPage < section->pageCount - 1) {
      section->currentPage++;
    } else {
      // We don't want to delete the section mid-render, so grab the semaphore
      {
        RenderLock lock(*this);
        nextPageNumber = 0;
        currentSpineIndex++;
        section.reset();
      }
    }
  } else {
    if (section->currentPage > 0) {
      section->currentPage--;
    } else if (currentSpineIndex > 0) {
      // We don't want to delete the section mid-render, so grab the semaphore
      {
        RenderLock lock(*this);
        nextPageNumber = 0;
        pendingPageJump = std::numeric_limits<uint16_t>::max();
        currentSpineIndex--;
        section.reset();
      }
    }
  }
#if ENABLE_READING_STATS
  stats.totalPagesTurned++;
  globalStats.totalPagesTurned++;
  if (epub) {
    ReadingStatsStore::getInstance().recordPageTurn(epub->getCachePath());
  }
#endif  // ENABLE_READING_STATS
  lastPageTurnTime = millis();
  requestUpdate();
}

void EpubReaderActivity::render(RenderLock&& lock) {
  pendingSilentIndexing = false;
  if (!epub) {
    renderer.clearScreen();
    renderer.drawCenteredText(UI_12_FONT_ID, 300, "Error: No book loaded", true, EpdFontFamily::BOLD);
    renderer.displayBuffer();
    return;
  }

#if ENABLE_TEXT_SELECTION
  if (selectionMode) {
    if (selectionPopup.processRender(renderer, mappedInput)) {
      return;
    }
    if (selectionNeedsWordReload) {
      if (!section || !refreshSelectionWords()) {
        exitSelectionMode();
        return;
      }
      selectionBaseSnapshot.reset();
      selectionForceFullRedraw = true;
    }
    if (selectionBaseSnapshot) {
      drawSelectionOverlay(!selectionForceFullRedraw && selectionOverlayInitialized);
      renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    } else if (section) {
      if (selModel.words.empty()) {
        refreshSelectionWords();
      }
      if (auto page = section->loadPageFromSectionFile()) {
        int mTop, mRight, mBottom, mLeft;
        renderer.getOrientedViewableTRBL(&mTop, &mRight, &mBottom, &mLeft);
        mTop += SETTINGS.screenMargin + features::status_overlay::topInset();
        mLeft += SETTINGS.screenMargin;
        renderer.clearScreen();
        page->renderText(renderer, SETTINGS.getReaderFontId(), mLeft, mTop);
        if (!selectionSnapshotFallback) {
          const size_t snapshotSize = renderer.getBufferSize();
          if (heapguard::canAllocate(snapshotSize, heapguard::kLowFloorBytes)) {
            selectionBaseSnapshot = makeUniqueNoThrow<uint8_t[]>(snapshotSize);
          }
          if (selectionBaseSnapshot) {
            memcpy(selectionBaseSnapshot.get(), renderer.getFrameBuffer(), snapshotSize);
            LOG_DBG("ERS", "Selection snapshot captured (%d bytes)", static_cast<int>(snapshotSize));
          } else {
            LOG_ERR("ERS", "Selection snapshot unavailable (%d bytes): low heap (%u free)",
                    static_cast<int>(snapshotSize), static_cast<unsigned>(heapguard::freeBytes()));
            selectionSnapshotFallback = true;
          }
        }
        drawSelectionOverlay(false);
        renderer.displayBuffer(HalDisplay::FAST_REFRESH);
      }
    }
    return;
  }
#endif  // ENABLE_TEXT_SELECTION

  // Guard: check spine bounds
  const int spineItemsCount = epub->getSpineItemsCount();
  const auto showPendingSyncSaveError = [this]() {
    if (!pendingSyncSaveError) return;
    pendingSyncSaveError = false;
    GUI.drawPopup(renderer, tr(STR_SAVE_PROGRESS_FAILED));
  };
  if (currentSpineIndex < 0) {
    currentSpineIndex = 0;
  }
  if (currentSpineIndex > spineItemsCount) {
    currentSpineIndex = spineItemsCount;
  }

  // Show end of book screen
  if (currentSpineIndex == spineItemsCount) {
    renderer.clearScreen();
    renderer.drawCenteredText(UI_12_FONT_ID, 300, tr(STR_END_OF_BOOK), true, EpdFontFamily::BOLD);
    renderer.displayBuffer();
    automaticPageTurnActive = false;
    showPendingSyncSaveError();
    return;
  }

  // Guard: ensure current spine index is within valid range
  if (currentSpineIndex < 0 || currentSpineIndex >= spineItemsCount) {
    renderer.clearScreen();
    renderer.drawCenteredText(UI_12_FONT_ID, 300, "Error: Invalid chapter", true, EpdFontFamily::BOLD);
    renderer.displayBuffer();
    automaticPageTurnActive = false;
    return;
  }

  // Apply screen viewable areas and additional padding
  int orientedMarginTop, orientedMarginRight, orientedMarginBottom, orientedMarginLeft;
  renderer.getOrientedViewableTRBL(&orientedMarginTop, &orientedMarginRight, &orientedMarginBottom,
                                   &orientedMarginLeft);
  orientedMarginTop += SETTINGS.screenMargin + features::status_overlay::topInset();
  orientedMarginLeft += SETTINGS.screenMargin;
  orientedMarginRight += SETTINGS.screenMargin;
  orientedMarginBottom += SETTINGS.screenMargin;

  const uint16_t viewportWidth = renderer.getScreenWidth() - orientedMarginLeft - orientedMarginRight;
  const uint16_t viewportHeight = renderer.getScreenHeight() - orientedMarginTop - orientedMarginBottom;

  if (heapguard::freeBytes() < heapguard::kCriticalFloorBytes) {
    LOG_ERR("ERS", "Heap below critical floor for page render: %u free, %u largest; reclaiming",
            static_cast<unsigned>(heapguard::freeBytes()), static_cast<unsigned>(heapguard::largestBlock()));
    reclaimHeapForRender();
    if (heapguard::freeBytes() < heapguard::kCriticalFloorBytes) {
      LOG_ERR("ERS", "Still below critical floor after reclaim: %u free",
              static_cast<unsigned>(heapguard::freeBytes()));
      // Not STR_PAGE_LOAD_ERROR: this is an out-of-memory refusal and the SD cache is
      // fine. Reporting it as a page load error sends the next reader of this code
      // hunting a corrupt section file that was never corrupt.
      renderReaderError(StrId::STR_MEMORY_ERROR);
      automaticPageTurnActive = false;
      showPendingSyncSaveError();
      return;
    }
    LOG_INF("ERS", "Reclaim cleared the floor: %u free; rendering", static_cast<unsigned>(heapguard::freeBytes()));
  }

  if (!section) {
    LOG_DBG("ERS", "Loading file: %s, index: %d", epub->getSpineItem(currentSpineIndex).href.c_str(),
            currentSpineIndex);
    section = makeUniqueNoThrow<Section>(epub, currentSpineIndex, renderer);
    if (!section) {
      LOG_ERR("ERS", "Failed to allocate section (heap=%u)", static_cast<unsigned>(esp_get_free_heap_size()));
      renderReaderError(StrId::STR_PAGE_LOAD_ERROR);
      automaticPageTurnActive = false;
      showPendingSyncSaveError();
      return;
    }

    if (!section->loadSectionFile(SETTINGS.getReaderFontId(), SETTINGS.getReaderLineCompression(),
                                  SETTINGS.extraParagraphSpacing, SETTINGS.forceParagraphIndents,
                                  SETTINGS.paragraphAlignment, viewportWidth, viewportHeight,
                                  SETTINGS.hyphenationEnabled, SETTINGS.embeddedStyle, SETTINGS.imageRendering,
                                  SETTINGS.focusReadingEnabled, SETTINGS.guideReadingEnabled)) {
      LOG_DBG("ERS", "Cache not found, building...");

      if (previewRenderOnly) {
        // A full section re-index cannot run here: the options overlay path executes on the
        // main loop task with ~48KB less free heap (menu page buffer + overlay state), and a
        // failed allocation inside the parse/layout chain aborts (-fno-exceptions). Draw a
        // placeholder instead; the real rebuild happens when returning to the reader.
        section.reset();
        renderer.clearScreen();
        renderer.drawCenteredText(UI_12_FONT_ID, renderer.getScreenHeight() / 4, tr(STR_PREVIEW_UNAVAILABLE), true,
                                  EpdFontFamily::BOLD);
        return;
      }
      renderer.clearScreen();
      GUI.drawPopup(renderer, tr(STR_INDEXING));

      // Lend the framebuffer's 48 KB to the blocking chapter build. The popup
      // above is already on the panel and e-ink holds it without our help, and
      // every path out of this branch redraws the whole screen (clearScreen()
      // below, or renderReaderError()), which is what the loan requires.
      //
      // The loan is confined to this scope because render() runs holding the
      // RenderLock: no other task can draw while it is open. The background
      // build in performDeferredSilentIndexingLocked() deliberately gets no
      // loan -- it runs inside the displayBufferAsync window with a real page
      // on screen.
      bool sectionBuilt;
      {
        GfxRenderer::FrameBufferLoan loan(renderer);
        sectionBuilt = section->createSectionFile(
            SETTINGS.getReaderFontId(), SETTINGS.getReaderLineCompression(), SETTINGS.extraParagraphSpacing,
            SETTINGS.forceParagraphIndents, SETTINGS.paragraphAlignment, viewportWidth, viewportHeight,
            SETTINGS.hyphenationEnabled, SETTINGS.embeddedStyle, SETTINGS.imageRendering, SETTINGS.focusReadingEnabled,
            SETTINGS.guideReadingEnabled, {this, &EpubReaderActivity::showLoadingPopupTrampoline});
      }

      if (!sectionBuilt) {
        const bool lostWords = ParsedText::heapTruncationTally() > 0;
        section.reset();
        // Own budget, not the page-load retry's: an SD page-load failure must not
        // spend the reclaim this chapter needs, nor the other way round.
        if (lostWords && truncationRetrySpineIndex_ != currentSpineIndex) {
          truncationRetrySpineIndex_ = currentSpineIndex;
          LOG_ERR("ERS", "Chapter lost words to the heap guard; reclaiming and rebuilding once");
          truncatedIndexRetryPending_ = true;
          // The framebuffer was lent to the build, so redraw it in full before
          // returning; loop() then reclaims and requests the rebuild.
          renderer.clearScreen();
          GUI.drawPopup(renderer, tr(STR_INDEXING));
          return;
        }
        LOG_ERR("ERS", lostWords ? "Chapter still loses words after reclaim; not showing a lossy chapter"
                                 : "Failed to persist page data to SD");
        truncationRetrySpineIndex_ = -1;
        resetPageLoadRetryState();
        showPendingSyncSaveError();
        renderReaderError(lostWords ? StrId::STR_CHAPTER_LOW_MEMORY : StrId::STR_LOAD_EPUB_FAILED);
        return;
      }
      truncationRetrySpineIndex_ = -1;
      heapDirtyFromIndexing_ = true;
      heapDefragReclaimAttempts_ = 0;
      heapDefragRetryAfterMs_ = 0;
    } else {
      LOG_DBG("ERS", "Cache found, skipping build...");
    }

    if (pendingPageJump.has_value()) {
      if (*pendingPageJump >= section->pageCount && section->pageCount > 0) {
        section->currentPage = section->pageCount - 1;
      } else {
        section->currentPage = *pendingPageJump;
      }
      pendingPageJump.reset();
    } else {
      section->currentPage = nextPageNumber;
      if (section->currentPage < 0) {
        section->currentPage = 0;
      } else if (section->currentPage >= section->pageCount && section->pageCount > 0) {
        LOG_DBG("ERS", "Clamping cached page %d to %d", section->currentPage, section->pageCount - 1);
        section->currentPage = section->pageCount - 1;
      }
    }

    if (!pendingAnchor.empty()) {
      if (const auto page = section->getPageForAnchor(pendingAnchor)) {
        section->currentPage = *page;
        LOG_DBG("ERS", "Resolved anchor '%s' to page %d", pendingAnchor.c_str(), *page);
      } else {
        LOG_DBG("ERS", "Anchor '%s' not found in section %d", pendingAnchor.c_str(), currentSpineIndex);
      }
      pendingAnchor.clear();
    }

    if (cachedVisibleTextOffset.has_value() || cachedChapterTotalPageCount > 0) {
      if (currentSpineIndex == cachedSpineIndex) {
        int newPage = section->currentPage;
        bool mappedOffset = false;
        if (cachedVisibleTextOffset.has_value()) {
          if (const auto offsetPage = section->getPageForVisibleTextOffset(*cachedVisibleTextOffset)) {
            newPage = *offsetPage;
            mappedOffset = true;
          }
        }
        if (!mappedOffset && cachedChapterTotalPageCount > 0 && section->pageCount != cachedChapterTotalPageCount) {
          const float progress =
              static_cast<float>(cachedChapterPageNumber) / static_cast<float>(cachedChapterTotalPageCount);
          newPage = static_cast<int>(progress * static_cast<float>(section->pageCount));
        }
        if (newPage < 0) {
          newPage = 0;
        } else if (section->pageCount > 0 && newPage >= section->pageCount) {
          newPage = section->pageCount - 1;
        }
        section->currentPage = newPage;
      }
      cachedChapterTotalPageCount = 0;
      cachedChapterPageNumber = 0;
      cachedVisibleTextOffset.reset();
    }

    if (pendingPercentJump && section->pageCount > 0) {
      // Apply the pending percent jump now that we know the new section's page count.
      int newPage = static_cast<int>(pendingSpineProgress * static_cast<float>(section->pageCount));
      if (newPage >= section->pageCount) {
        newPage = section->pageCount - 1;
      }
      section->currentPage = newPage;
      pendingPercentJump = false;
    }
  }

  if (APP_STATE.consumeTransparentSleepWakePaint()) {
    if (!previewRenderOnly && section) {
      persistRenderedPosition();
      silentIndexNextChapterIfNeeded(viewportWidth, viewportHeight);
    }
    showPendingSyncSaveError();
    return;
  }

  renderer.clearScreen();

  if (section->pageCount == 0) {
    LOG_DBG("ERS", "No pages to render");
    renderer.drawCenteredText(UI_12_FONT_ID, 300, tr(STR_EMPTY_CHAPTER), true, EpdFontFamily::BOLD);
    renderStatusBar();
    renderer.displayBuffer();
    automaticPageTurnActive = false;
    showPendingSyncSaveError();
    return;
  }

  // Set when the page render leaves the panel refreshing; this function then owns the
  // matching finishDisplayBuffer() and must not draw before calling it.
  bool refreshInFlight = false;

  if (section->currentPage < 0 || section->currentPage >= section->pageCount) {
    LOG_DBG("ERS", "Page out of bounds: %d (max %d)", section->currentPage, section->pageCount);
    renderer.drawCenteredText(UI_12_FONT_ID, 300, tr(STR_OUT_OF_BOUNDS), true, EpdFontFamily::BOLD);
    renderStatusBar();
    renderer.displayBuffer();
    automaticPageTurnActive = false;
    showPendingSyncSaveError();
    return;
  }

  {
    std::unique_ptr<Page> p;
    {
      SpiBusMutex::Guard guard;
      p = section->loadPageFromSectionFile();
    }
    if (!p) {
      if (pageLoadRetrySpineIndex != currentSpineIndex) {
        pageLoadRetrySpineIndex = currentSpineIndex;
        pageLoadRetryCount = 0;
      }

      if (pageLoadRetryCount < maxPageLoadRetryCount) {
        pageLoadRetryCount++;
        LOG_ERR("ERS", "Failed to load page from SD - clearing section cache and retrying (%u/%u)",
                static_cast<unsigned>(pageLoadRetryCount), static_cast<unsigned>(maxPageLoadRetryCount));
        section->clearCache();
        section.reset();
        requestUpdate();
        automaticPageTurnActive = false;
        return;
      }

      LOG_ERR("ERS", "Failed to load page from SD after retry; showing error");
      section->clearCache();
      section.reset();
      resetPageLoadRetryState();
      renderReaderError(StrId::STR_PAGE_LOAD_ERROR);
      automaticPageTurnActive = false;
      showPendingSyncSaveError();
      return;
    }
    resetPageLoadRetryState();

    // Collect footnotes from the loaded page
    currentPageFootnotes = std::move(p->footnotes);

    const auto start = millis();
    refreshInFlight = renderContents(std::move(p), orientedMarginTop, orientedMarginRight, orientedMarginBottom,
                                     orientedMarginLeft, !previewRenderOnly);
    LOG_DBG("ERS", "Rendered page in %dms", millis() - start);
  }
  if (!previewRenderOnly) {
    silentIndexNextChapterIfNeeded(viewportWidth, viewportHeight);
  }

  // The payoff for the async refresh: build the next chapter's cache while the panel is
  // still drawing this page, instead of after it. Layout only reads font metrics and the
  // SD card, never the framebuffer, which is what the async window requires.
  //
  // Same input guard as the deferred path in loop(): a chapter build takes seconds, so
  // don't start one under someone turning pages. If it doesn't run here, the flag stays
  // set and loop() picks it up once idle, exactly as before.
  if (refreshInFlight && pendingSilentIndexing && !inputIsPending()) {
    pendingSilentIndexing = false;
    // ...Locked: render() already holds the (non-recursive) rendering mutex.
    performDeferredSilentIndexingLocked();
  }
  if (refreshInFlight) {
    renderer.finishDisplayBuffer();
    refreshInFlight = false;
  }

  if (!previewRenderOnly) {
    persistRenderedPosition();
#if ENABLE_READING_STATS
    queueCompletionPromptIfNeeded();
#endif  // ENABLE_READING_STATS

    showPendingSyncSaveError();

    if (pendingScreenshot) {
      pendingScreenshot = false;
      ScreenshotUtil::takeScreenshot(renderer);
    }
  }
}

void EpubReaderActivity::silentIndexNextChapterIfNeeded(const uint16_t viewportWidth, const uint16_t viewportHeight) {
  if (previewRenderOnly) {
    return;
  }

  if (!epub || !section || section->pageCount < 2) {
    return;
  }

  // Build the next chapter cache while the penultimate page is on screen.
  if (section->currentPage != section->pageCount - 2) {
    return;
  }

  const int nextSpineIndex = currentSpineIndex + 1;
  if (nextSpineIndex < 0 || nextSpineIndex >= epub->getSpineItemsCount()) {
    return;
  }

  pendingSilentIndexing = true;
  cachedViewportWidth = viewportWidth;
  cachedViewportHeight = viewportHeight;
}

bool EpubReaderActivity::inputIsPending() const {
  for (int i = 0; i <= static_cast<int>(MappedInputManager::Button::PageForward); ++i) {
    if (mappedInput.isPressed(static_cast<MappedInputManager::Button>(i))) {
      return true;
    }
  }
  return mappedInput.wasAnyPressed() || mappedInput.wasAnyReleased();
}

void EpubReaderActivity::performDeferredSilentIndexing() {
  // The loop's peek is only a cheap idle fast-path. Hold the real lock for the
  // entire cache load/build so render-task reads cannot race the shared book file.
  //
  // renderingMutex is NOT recursive (ActivityManager.cpp:38), so the lock lives here,
  // in the entry point loop() uses, and never inside the body. render() already holds
  // it and calls performDeferredSilentIndexingLocked() directly.
  RenderLock lock(*this);
  performDeferredSilentIndexingLocked();
}

void EpubReaderActivity::performDeferredSilentIndexingLocked() {
  if (previewRenderOnly) {
    return;
  }
  if (!epub || !section || section->pageCount < 2) {
    return;
  }

  // Build the next chapter cache while the penultimate page is on screen.
  if (section->currentPage != section->pageCount - 2) {
    return;
  }

  const int nextSpineIndex = currentSpineIndex + 1;
  if (nextSpineIndex < 0 || nextSpineIndex >= epub->getSpineItemsCount()) {
    return;
  }

  if (heapguard::pressure() != heapguard::Pressure::Normal) {
    LOG_INF("ERS", "Silent next-chapter indexing skipped: low heap (%u, need %u)",
            static_cast<unsigned>(heapguard::freeBytes()), static_cast<unsigned>(heapguard::kLowFloorBytes));
    return;
  }

  Section nextSection(epub, nextSpineIndex, renderer);
  if (nextSection.loadSectionFile(SETTINGS.getReaderFontId(), SETTINGS.getReaderLineCompression(),
                                  SETTINGS.extraParagraphSpacing, SETTINGS.forceParagraphIndents,
                                  SETTINGS.paragraphAlignment, cachedViewportWidth, cachedViewportHeight,
                                  SETTINGS.hyphenationEnabled, SETTINGS.embeddedStyle, SETTINGS.imageRendering,
                                  SETTINGS.focusReadingEnabled, SETTINGS.guideReadingEnabled)) {
    return;
  }

  LOG_DBG("ERS", "Silently indexing next chapter: %d", nextSpineIndex);
  if (!nextSection.createSectionFile(SETTINGS.getReaderFontId(), SETTINGS.getReaderLineCompression(),
                                     SETTINGS.extraParagraphSpacing, SETTINGS.forceParagraphIndents,
                                     SETTINGS.paragraphAlignment, cachedViewportWidth, cachedViewportHeight,
                                     SETTINGS.hyphenationEnabled, SETTINGS.embeddedStyle, SETTINGS.imageRendering,
                                     SETTINGS.focusReadingEnabled, SETTINGS.guideReadingEnabled)) {
    LOG_WRN("ERS", "Failed silent indexing for chapter: %d", nextSpineIndex);
  }
}

bool EpubReaderActivity::saveProgress(int spineIndex, int currentPage, int pageCount) {
  std::optional<uint32_t> offset;
  if (section && spineIndex == currentSpineIndex && currentPage >= 0 && currentPage < section->pageCount) {
    offset = section->getVisibleTextOffsetForPage(static_cast<uint16_t>(currentPage));
  }
  return EpubReaderUtils::saveProgress(*epub, spineIndex, currentPage, pageCount, offset);
}

bool EpubReaderActivity::renderContents(std::unique_ptr<Page> page, const int orientedMarginTop,
                                        const int orientedMarginRight, const int orientedMarginBottom,
                                        const int orientedMarginLeft, const bool mayDeferRefresh) {
  bool refreshLeftInFlight = false;
  const auto t0 = millis();
  const int fontId = SETTINGS.getReaderFontId();

  auto* fcm = renderer.getFontCacheManager();
  const uint32_t heapBefore = esp_get_free_heap_size();
  std::optional<FontCacheManager::PrewarmScope> prewarmScope;
  if (heapBefore >= minHeapForFontPrewarm) {
    prewarmScope.emplace(fcm->createPrewarmScope());
    page->render(renderer, SETTINGS.getReaderFontId(), orientedMarginLeft, orientedMarginTop);
    prewarmScope->endScanAndPrewarm();
  } else {
    LOG_WRN("ERS", "Skipping font prewarm: heap=%u", static_cast<unsigned>(heapBefore));
  }
  fcm->logStats("prewarm");
  const auto tPrewarm = millis();

#if LOG_LEVEL >= 2
  const uint32_t heapAfter = esp_get_free_heap_size();
  // %u/%d against explicit casts, not %lu/%ld: these are uint32_t, and `long` is 32-bit on the
  // device but 64-bit on the host, so the wide specifiers read garbage in simulator and host
  // builds. A -2056 delta printed as 4294965240 there.
  LOG_DBG("ERS", "Heap: before=%u after=%u delta=%d", static_cast<unsigned>(heapBefore),
          static_cast<unsigned>(heapAfter), static_cast<int>(heapAfter) - static_cast<int>(heapBefore));
#endif

  const bool pageHasImages = page->hasImages();
  const bool needsTextGrayscale =
      SETTINGS.textAntiAliasing && !renderer.isDarkMode() && renderer.fontSupportsGrayscale(fontId);
  const bool needsImageGrayscale = pageHasImages;
  const bool needsAnyGrayscale = needsTextGrayscale || needsImageGrayscale;
  const bool cleanImageBasePending = pagesUntilFullRefresh <= 1;

  const auto paintReaderChrome = [&] {
#if ENABLE_ANNOTATIONS
    if (!previewRenderOnly && section) {
      renderAnnotations(*page, orientedMarginLeft, orientedMarginTop);
    }
#endif
    renderStatusBar();
#if ENABLE_BOOKMARKS
    if (pendingBookmarkFeedback) {
      constexpr unsigned long BOOKMARK_FEEDBACK_DURATION_MS = 1200;
      if (millis() - bookmarkFeedbackShowTime < BOOKMARK_FEEDBACK_DURATION_MS) {
        StrId msgId = StrId::STR_BOOKMARK_ADDED;
        if (bookmarkFeedbackType == BookmarkFeedbackType::Removed) {
          msgId = StrId::STR_BOOKMARK_REMOVED;
        } else if (bookmarkFeedbackType == BookmarkFeedbackType::LimitReached) {
          msgId = StrId::STR_BOOKMARK_LIMIT_REACHED;
        }
        GUI.drawPopup(renderer, I18N.get(msgId));
        requestUpdate();
      } else {
        pendingBookmarkFeedback = false;
      }
    }
#endif
  };

  page->render(renderer, fontId, orientedMarginLeft, orientedMarginTop);
#if ENABLE_TEXT_SELECTION
  if (!previewRenderOnly && section) {
    buildSelectionPageIndex(*page, orientedMarginTop, orientedMarginRight, orientedMarginBottom, orientedMarginLeft);
  }
#endif
  paintReaderChrome();
  const auto tBwRender = millis();

  if (pageHasImages) {
    if (!previewRenderOnly) {
      int16_t imgX, imgY, imgW, imgH;
      if (page->getImageBoundingBox(imgX, imgY, imgW, imgH)) {
        renderer.fillRect(imgX + orientedMarginLeft, imgY + orientedMarginTop, imgW, imgH, false);
        if (cleanImageBasePending) {
          renderer.displayBuffer(HalDisplay::HALF_REFRESH);
        }
        renderer.displayBuffer(HalDisplay::FAST_REFRESH);

        page->render(renderer, SETTINGS.getReaderFontId(), orientedMarginLeft, orientedMarginTop);
        renderer.displayBuffer(HalDisplay::FAST_REFRESH);
      } else {
        renderer.displayBuffer(HalDisplay::HALF_REFRESH);
      }
      // The grayscale pass below leaves gray charge in the image region that a
      // plain fast diff on the *next* page can't clear, so text there ghosts
      // gray (upstream #2190). Force the next ordinary page onto the HALF
      // ghost-cleanup path, which drives every pixel to its target regardless
      // of residue.
      pagesUntilFullRefresh = 1;
    }
  } else if (!previewRenderOnly) {
    // Only the plain-text path may defer: the image branch above and the grayscale
    // pass below both keep drawing after the display call, and the async window
    // forbids touching the framebuffer until finishDisplayBuffer().
    if (mayDeferRefresh && !needsAnyGrayscale) {
      ReaderUtils::displayWithRefreshCycleAsync(renderer, pagesUntilFullRefresh);
      refreshLeftInFlight = true;
    } else {
      ReaderUtils::displayWithRefreshCycle(renderer, pagesUntilFullRefresh);
    }
  }
  const auto tDisplay = millis();

  if (needsAnyGrayscale && !previewRenderOnly) {
    ReaderUtils::renderAntiAliased(
        renderer,
        [&] {
          if (needsTextGrayscale) {
            page->render(renderer, fontId, orientedMarginLeft, orientedMarginTop);
          } else {
            page->renderImages(renderer, fontId, orientedMarginLeft, orientedMarginTop);
          }
        },
        [&] {
          page->render(renderer, fontId, orientedMarginLeft, orientedMarginTop);
          paintReaderChrome();
        });
    const auto tEnd = millis();
    LOG_DBG("ERS", "Page render: prewarm=%lums bw_render=%lums display=%lums gray=%lums total=%lums", tPrewarm - t0,
            tBwRender - tPrewarm, tDisplay - tBwRender, tEnd - tDisplay, tEnd - t0);
  } else {
    const auto tEnd = millis();
    LOG_DBG("ERS", "Page render: prewarm=%lums bw_render=%lums display=%lums total=%lums", tPrewarm - t0,
            tBwRender - tPrewarm, tDisplay - tBwRender, tEnd - t0);
  }
  return refreshLeftInFlight;
}

void EpubReaderActivity::renderStatusBar() const {
  if (!epub || !section) {
    return;
  }

  // Calculate progress in book
  const float sectionChapterProg =
      (section->pageCount > 0) ? static_cast<float>(section->currentPage) / section->pageCount : 0.0f;
  const float bookProgress = epub->calculateProgress(currentSpineIndex, sectionChapterProg) * 100;

  const int currentPage = section->currentPage + 1;
  const int pageCount = section->pageCount;

  std::string title;

  if (automaticPageTurnActive) {
    title = tr(STR_AUTO_TURN_ENABLED) + std::to_string(pageTurnDuration / 1000) + "s";
  } else if (SETTINGS.statusBarTitle == CrossPointSettings::STATUS_BAR_TITLE::CHAPTER_TITLE) {
    title = tr(STR_UNNAMED);
    const int tocIndex = epub->getTocIndexForSpineIndex(currentSpineIndex);
    if (tocIndex != -1) {
      const auto tocItem = epub->getTocItem(tocIndex);
      title = tocItem.title;
    }

  } else if (SETTINGS.statusBarTitle == CrossPointSettings::STATUS_BAR_TITLE::BOOK_TITLE) {
    title = epub->getTitle();
  }

#if ENABLE_BOOKMARKS
  const bool isPageBookmarked = BOOKMARKS.hasBookmarkForPage(
      static_cast<uint16_t>(currentSpineIndex),
      (section->pageCount > 0) ? static_cast<float>(section->currentPage) / section->pageCount : 0.0f,
      section->pageCount);
#else
  constexpr bool isPageBookmarked = false;
#endif
  GUI.drawStatusBar(renderer, bookProgress, currentPage, pageCount, title, isPageBookmarked);
}

void EpubReaderActivity::navigateToHref(const std::string& hrefStr, const bool savePosition) {
  if (!epub) return;

  std::string anchor;
  const auto hashPos = hrefStr.find('#');
  if (hashPos != std::string::npos && hashPos + 1 < hrefStr.size()) {
    anchor = hrefStr.substr(hashPos + 1);
  }

  const bool sameFile = !hrefStr.empty() && hrefStr[0] == '#';
  const int targetSpineIndex = sameFile ? currentSpineIndex : epub->resolveHrefToSpineIndex(hrefStr);
  if (targetSpineIndex < 0) {
    LOG_DBG("ERS", "Could not resolve href: %s", hrefStr.c_str());
    return;
  }

  if (savePosition) {
    if (footnoteDepth == MAX_FOOTNOTE_DEPTH) {
      std::copy(savedPositions + 1, savedPositions + MAX_FOOTNOTE_DEPTH, savedPositions);
      footnoteDepth--;
    }
    const int page = section ? section->currentPage : nextPageNumber;
    savedPositions[footnoteDepth] = {currentSpineIndex, page};
    footnoteDepth++;
    LOG_DBG("ERS", "Saved position [%d]: spine %d, page %d", footnoteDepth, currentSpineIndex, page);
  }

  {
    RenderLock lock(*this);
    pendingAnchor = std::move(anchor);
    currentSpineIndex = targetSpineIndex;
    nextPageNumber = 0;
    section.reset();
  }
  requestUpdate();
  LOG_DBG("ERS", "Navigated to spine %d for href: %s", targetSpineIndex, hrefStr.c_str());
}

void EpubReaderActivity::saveLinkStack() const {
  if (!epub || footnoteDepth <= 0) {
    return;
  }
  LinkStack stack;
  stack.depth = footnoteDepth;
  for (int i = 0; i < footnoteDepth; i++) {
    stack.entries[i] = {savedPositions[i].spineIndex, savedPositions[i].pageNumber};
  }
  if (!saveLinkStackFile(epub->getCachePath(), stack)) {
    LOG_ERR("ERS", "Failed to write link stack");
  }
}

void EpubReaderActivity::loadLinkStack() {
  if (!epub) {
    return;
  }
  LinkStack stack;
  if (!loadLinkStackFile(epub->getCachePath(), epub->getSpineItemsCount(), stack)) {
    return;
  }
  footnoteDepth = stack.depth;
  for (int i = 0; i < footnoteDepth; i++) {
    savedPositions[i] = {stack.entries[i].spineIndex, stack.entries[i].pageNumber};
  }
  LOG_DBG("ERS", "Loaded link stack, depth %d", footnoteDepth);
}

void EpubReaderActivity::restoreSavedPosition() {
  if (footnoteDepth <= 0) return;
  footnoteDepth--;
  const auto& pos = savedPositions[footnoteDepth];
  LOG_DBG("ERS", "Restoring position [%d]: spine %d, page %d", footnoteDepth, pos.spineIndex, pos.pageNumber);

  {
    RenderLock lock(*this);
    currentSpineIndex = pos.spineIndex;
    nextPageNumber = pos.pageNumber;
    section.reset();
  }
  requestUpdate();
}

#if ENABLE_TEXT_SELECTION
// ---------- Text selection mode ----------

bool EpubReaderActivity::collectSelectableWords(const Page& page, const int marginLeft, const int marginTop,
                                                std::vector<selection::SelWord>& out, const bool bounded) const {
  const int fontId = SETTINGS.getReaderFontId();
  const int lineHeight = renderer.getLineHeight(fontId);

  out.clear();
  size_t wordCount = 0;
  size_t textBytes = 0;
  for (const auto& el : page.elements) {
    if (el->getTag() != TAG_PageLine) {
      continue;
    }
    const auto* line = static_cast<const PageLine*>(el.get());
    const TextBlock* block = line->getBlock().get();
    if (!block) {
      continue;
    }
    for (const std::string& word : block->getWords()) {
      if (!word.empty() && word != " ") {
        ++wordCount;
        textBytes += word.size();
      }
    }
  }
  if (bounded && (wordCount > kMaxSelectionWords || textBytes > kMaxSelectionTextBytes)) {
    LOG_WRN("ERS", "SELECTION_INDEX_FALLBACK bounds words=%u text=%u", static_cast<unsigned>(wordCount),
            static_cast<unsigned>(textBytes));
    return false;
  }
  if (bounded && wordCount > 0) {
    // Gate on what this actually allocates, not on ReaderOptionsMemoryPolicy. That policy
    // reserves kReserveLargestBlock (48000 = one framebuffer) on top of the request, which is
    // right for tryCaptureSelectionSnapshotFromFramebuffer -- it really does snapshot a
    // framebuffer -- and wrong here, where we retain a word index. Retaining 2,306 bytes was
    // being refused for want of 50,306 contiguous, against an X4 whose largest block measures
    // 17-41 KB. The gate could therefore never pass on device, so the index was always dropped;
    // selection mode then reported "stale-or-unavailable" and reloaded the page from the
    // section file on every entry, and the rebuilt word indices no longer matched a persisted
    // highlight, which re-rendered on word 0. One mis-scoped constant, three symptoms.
    //
    // The vector is the single contiguous allocation; the word strings are separate. Charging
    // the whole retained size to the contiguous check is deliberately conservative.
    const size_t retainedBytes = wordCount * sizeof(selection::SelWord) + textBytes;
    if (!heapguard::canAllocate(retainedBytes)) {
      LOG_WRN("ERS", "SELECTION_INDEX_FALLBACK heap words=%u bytes=%u free=%u largest=%u",
              static_cast<unsigned>(wordCount), static_cast<unsigned>(retainedBytes),
              static_cast<unsigned>(heapguard::freeBytes()), static_cast<unsigned>(heapguard::largestBlock()));
      return false;
    }
  }
  if (out.capacity() < wordCount) {
    out.reserve(wordCount);
  }
  uint16_t lineId = 0;
  for (const auto& el : page.elements) {
    if (el->getTag() != TAG_PageLine) {
      continue;
    }
    const auto* line = static_cast<const PageLine*>(el.get());
    const TextBlock* block = line->getBlock().get();
    if (block == nullptr) {
      ++lineId;
      continue;
    }
    const auto& words = block->getWords();
    const auto& xpos = block->getWordXpos();
    const auto& styles = block->getWordStyles();
    for (size_t i = 0; i < words.size() && i < xpos.size(); ++i) {
      if (words[i].empty() || words[i] == " ") {
        continue;
      }
      selection::SelWord sw;
      sw.x = static_cast<int16_t>(line->xPos + xpos[i] + marginLeft);
      sw.y = static_cast<int16_t>(line->yPos + marginTop);
      const auto style = i < styles.size() ? styles[i] : EpdFontFamily::REGULAR;
      sw.w = static_cast<int16_t>(renderer.getTextWidth(fontId, words[i].c_str(), style));
      sw.h = static_cast<int16_t>(lineHeight);
      sw.lineId = lineId;
      sw.text = words[i];
      out.push_back(std::move(sw));
    }
    ++lineId;
  }
  if (out.empty()) {
    // This was the function's only unlogged exit, and it is why
    // "Selection index retained" was never observed on hardware:
    // buildSelectionPageIndex turns a false from here into its own silent
    // `return false`, so the whole chain produced no line at all. The premise
    // that "every exit path logs, including wordCount == 0" was exactly wrong
    // about this one.
    //
    // Both causes are worth telling apart. counted == 0 is a genuinely empty
    // page. counted > 0 with nothing emitted is a defect rather than a quiet
    // no-op: the counting loop above reads block->getWords(), but the emit loop
    // is additionally bounded by getWordXpos(), so a block whose word
    // x-positions are missing counts words it can never emit.
    LOG_WRN("ERS", "SELECTION_INDEX_FALLBACK empty counted=%u emitted=0 lines=%u", static_cast<unsigned>(wordCount),
            static_cast<unsigned>(lineId));
    return false;
  }
  return true;
}

selection::PageGenerationKey EpubReaderActivity::currentSelectionGeneration() const {
  int marginTop, marginRight, marginBottom, marginLeft;
  renderer.getOrientedViewableTRBL(&marginTop, &marginRight, &marginBottom, &marginLeft);
  marginTop += SETTINGS.screenMargin + features::status_overlay::topInset();
  marginLeft += SETTINGS.screenMargin;
  marginRight += SETTINGS.screenMargin;
  marginBottom += SETTINGS.screenMargin;
  selection::PageGenerationKey key;
  key.book = reinterpret_cast<uintptr_t>(epub.get());
  key.spine = currentSpineIndex;
  key.page = section ? section->currentPage : -1;
  key.marginTop = static_cast<int16_t>(marginTop);
  key.marginRight = static_cast<int16_t>(marginRight);
  key.marginBottom = static_cast<int16_t>(marginBottom);
  key.marginLeft = static_cast<int16_t>(marginLeft);
  key.screenWidth = static_cast<int16_t>(renderer.getScreenWidth());
  key.screenHeight = static_cast<int16_t>(renderer.getScreenHeight());
  key.fontId = static_cast<int16_t>(SETTINGS.getReaderFontId());
  key.orientation = static_cast<uint8_t>(renderer.getOrientation());
  key.lineCompression = SETTINGS.getReaderLineCompression();
  key.extraParagraphSpacing = SETTINGS.extraParagraphSpacing;
  key.forceParagraphIndents = SETTINGS.forceParagraphIndents;
  key.paragraphAlignment = SETTINGS.paragraphAlignment;
  key.hyphenationEnabled = SETTINGS.hyphenationEnabled;
  key.embeddedStyle = SETTINGS.embeddedStyle;
  key.imageRendering = SETTINGS.imageRendering;
  key.focusReadingEnabled = SETTINGS.focusReadingEnabled;
  key.guideReadingEnabled = SETTINGS.guideReadingEnabled;
  return key;
}

bool EpubReaderActivity::buildSelectionPageIndex(const Page& page, const int marginTop, const int marginRight,
                                                 const int marginBottom, const int marginLeft) {
  (void)marginRight;
  (void)marginBottom;
  invalidateSelectionPageIndex();
#ifdef SIMULATOR
  if (std::getenv("FORKDRIFT_SIMULATOR_SELECTION_INDEX_FALLBACK") != nullptr) {
    LOG_INF("ERS", "SELECTION_INDEX_FALLBACK forced");
    return false;
  }
#endif
  if (!collectSelectableWords(page, marginLeft, marginTop, selectionPageIndex, true)) {
    selectionPageIndex.clear();
    return false;
  }
  selectionPageGeneration = currentSelectionGeneration();
  LOG_DBG("ERS", "Selection index retained: words=%u", static_cast<unsigned>(selectionPageIndex.size()));
#ifdef SIMULATOR
  LOG_INF("SMOKE", "SMOKE_SELECTION_INDEX_RETAINED=%u", static_cast<unsigned>(selectionPageIndex.size()));
#endif
  return true;
}

void EpubReaderActivity::invalidateSelectionPageIndex() {
  selectionPageGeneration.reset();
  selectionPageIndex.clear();
}

bool EpubReaderActivity::tryCaptureSelectionSnapshotFromFramebuffer() {
  if (selectionBaseSnapshot) {
    return true;
  }
  const size_t snapshotSize = renderer.getBufferSize();
  ReaderMemorySnapshot snapshot{ESP.getFreeHeap(), ESP.getMaxAllocHeap()};
  if (!ReaderOptionsMemoryPolicy::canRetainPreview(snapshot, snapshotSize)) {
    return false;
  }
  selectionBaseSnapshot = makeUniqueNoThrow<uint8_t[]>(snapshotSize);
  if (!selectionBaseSnapshot) {
    return false;
  }
  memcpy(selectionBaseSnapshot.get(), renderer.getFrameBuffer(), snapshotSize);
  return true;
}

void EpubReaderActivity::enterSelectionMode(std::unique_ptr<uint8_t[]> transferredSnapshot) {
  if (!section || selectionMode) {
    return;
  }
  const selection::PageGenerationKey generation = currentSelectionGeneration();
  if (selectionPageGeneration && *selectionPageGeneration == generation && !selectionPageIndex.empty()) {
    selModel.words.swap(selectionPageIndex);
    LOG_INF("ERS", "Selection index reused: words=%u", static_cast<unsigned>(selModel.words.size()));
#ifdef SIMULATOR
    LOG_INF("SMOKE", "SMOKE_SELECTION_CONTENT_LOADS=0");
#endif
  } else {
    LOG_WRN("ERS", "SELECTION_INDEX_FALLBACK stale-or-unavailable");
    auto page = section->loadPageFromSectionFile();
    ++selectionContentLoads;
    LOG_INF("ERS", "Selection content load #%u", static_cast<unsigned>(selectionContentLoads));
#ifdef SIMULATOR
    LOG_INF("SMOKE", "SMOKE_SELECTION_CONTENT_LOADS=%u", static_cast<unsigned>(selectionContentLoads));
#endif
    if (!page) {
      LOG_ERR("ERS", "Selection: failed to load page");
      return;
    }

    int marginTop, marginRight, marginBottom, marginLeft;
    renderer.getOrientedViewableTRBL(&marginTop, &marginRight, &marginBottom, &marginLeft);
    marginTop += SETTINGS.screenMargin + features::status_overlay::topInset();
    marginLeft += SETTINGS.screenMargin;
    collectSelectableWords(*page, marginLeft, marginTop, selModel.words, false);
  }

  if (selModel.words.empty()) {
    LOG_INF("ERS", "Selection: no selectable words on page");
    return;
  }
  mappedInput.setReaderMode(false);
  selectionMode = true;
  selModel.anchored = false;
  selModel.cursor = 0;
  selModel.anchor = 0;
  selectionSnapshotFallback = false;
  selectionOverlayInitialized = false;
  selectionForceFullRedraw = true;
  selectionPreviousRuns.clear();
  selectionCurrentRuns.clear();
  selectionPreviousRuns.reserve(selModel.words.size());
  selectionCurrentRuns.reserve(selModel.words.size());
  selectionPreferredAction = selection_capture::Action::BookNotes;
  if (transferredSnapshot) {
    selectionBaseSnapshot = std::move(transferredSnapshot);
  } else if (!selectionBaseSnapshot) {
    tryCaptureSelectionSnapshotFromFramebuffer();
  }
  requestUpdate();
}

void EpubReaderActivity::exitSelectionMode() {
  selectionMode = false;
  mappedInput.setReaderMode(true);
  selModel.anchored = false;
  selectionBaseSnapshot.reset();
  selectionSnapshotFallback = false;
  selectionContentLoads = 0;
  selectionNeedsWordReload = false;
  selectionOverlayInitialized = false;
  selectionForceFullRedraw = true;
  selectionPreferredAction = selection_capture::Action::BookNotes;
  selectionPreviousRuns.clear();
  selectionCurrentRuns.clear();
  if (selectionPageGeneration && *selectionPageGeneration == currentSelectionGeneration() &&
      selectionPageIndex.empty()) {
    selModel.words.swap(selectionPageIndex);
  } else {
    selModel.words.clear();
  }
  requestUpdate();
}

bool EpubReaderActivity::refreshSelectionWords() {
  if (!section) {
    return false;
  }
  auto page = section->loadPageFromSectionFile();
  ++selectionContentLoads;
  LOG_INF("ERS", "SELECTION_INDEX_FALLBACK content-load=%u", static_cast<unsigned>(selectionContentLoads));
#ifdef SIMULATOR
  LOG_INF("SMOKE", "SMOKE_SELECTION_CONTENT_LOADS=%u", static_cast<unsigned>(selectionContentLoads));
#endif
  if (!page) {
    return false;
  }
  int marginTop, marginRight, marginBottom, marginLeft;
  renderer.getOrientedViewableTRBL(&marginTop, &marginRight, &marginBottom, &marginLeft);
  marginTop += SETTINGS.screenMargin + features::status_overlay::topInset();
  marginLeft += SETTINGS.screenMargin;
  collectSelectableWords(*page, marginLeft, marginTop, selModel.words, false);
  selectionPreviousRuns.clear();
  selectionCurrentRuns.clear();
  selectionPreviousRuns.reserve(selModel.words.size());
  selectionCurrentRuns.reserve(selModel.words.size());
  selectionOverlayInitialized = false;
  selectionForceFullRedraw = true;
  selectionNeedsWordReload = false;
  return !selModel.words.empty();
}

void EpubReaderActivity::selectionTurnPage(const bool forward) {
  if (!selectionMode || !section) {
    return;
  }
  const int spineBefore = currentSpineIndex;
  pageTurn(forward);
  if (currentSpineIndex != spineBefore || !section) {
    exitSelectionMode();
    return;
  }
  selModel.words.clear();
  selModel.cursor = 0;
  selModel.anchor = 0;
  selModel.anchored = false;
  invalidateSelectionPageIndex();
  selectionBaseSnapshot.reset();
  selectionNeedsWordReload = true;
  selectionOverlayInitialized = false;
  selectionForceFullRedraw = true;
  requestUpdate();
}

std::string EpubReaderActivity::selectedText() const {
  const auto [lo, hi] = selection::span(selModel);
  return selection::joinSpanFormatted(selModel.words, lo, hi);
}

std::string EpubReaderActivity::selectionLocation() const {
  char buf[96];
  const int page = section ? section->currentPage + 1 : 0;
  const int pages = section ? section->pageCount : 0;
  const int pct = roundPercent(getCurrentBookProgressPercent());
  const int tocIdx = epub ? epub->getSpineItem(currentSpineIndex).tocIndex : -1;
  std::string chapter = tocIdx >= 0 && epub ? epub->getTocItem(tocIdx).title : std::string();
  if (chapter.size() > 40) {
    chapter.resize(40);
  }
  if (!chapter.empty()) {
    snprintf(buf, sizeof(buf), "%s, p%d/%d (%d%%)", chapter.c_str(), page, pages, pct);
  } else {
    snprintf(buf, sizeof(buf), "p%d/%d (%d%%)", page, pages, pct);
  }
  return std::string(buf);
}

void EpubReaderActivity::openSelectionActions() {
  const auto [lo, hi] = selection::span(selModel);
  const bool singleWord = lo == hi;

  selection_capture::ActionBuildOptions options;
#if ENABLE_DICTIONARY
  options.dictionary = singleWord;
#endif
  options.anki = core::FeatureCatalog::isEnabled("anki_support");
#if ENABLE_ANNOTATIONS
  options.annotations = true;
  options.removeHighlight = section && ANNOTATIONS.removeCandidateAt(static_cast<uint16_t>(currentSpineIndex),
                                                                     static_cast<uint16_t>(section->currentPage),
                                                                     static_cast<uint16_t>(selModel.cursor));
  const uint16_t page = section ? static_cast<uint16_t>(section->currentPage) : 0;
  const auto spineAnnotations = ANNOTATIONS.forSpine(static_cast<uint16_t>(currentSpineIndex));
  const bool alreadyHighlighted =
      std::any_of(spineAnnotations.begin(), spineAnnotations.end(), [&](const Annotation* existing) {
        return existing->page == page && existing->startWord == static_cast<uint16_t>(lo) &&
               existing->endWord == static_cast<uint16_t>(hi);
      });
  options.highlight = !alreadyHighlighted;
#endif
  const auto actions = selection_capture::buildActions(options);
  const int initialIndex = selection_capture::findActionIndex(actions, selectionPreferredAction);

  std::vector<std::string> items;
  items.reserve(actions.size());
  for (const selection_capture::Action action : actions) {
    switch (action) {
#if ENABLE_DICTIONARY
      case selection_capture::Action::Dictionary:
        items.push_back(I18N.get(StrId::STR_DICTIONARY));
        break;
#endif
      case selection_capture::Action::Anki:
        items.push_back(I18N.get(StrId::STR_ADD_TO_ANKI));
        break;
      case selection_capture::Action::BookNotes:
        items.push_back(I18N.get(StrId::STR_SAVE_TO_BOOK_NOTES));
        break;
#if ENABLE_ANNOTATIONS
      case selection_capture::Action::Highlight:
        items.push_back(I18N.get(StrId::STR_HIGHLIGHT));
        break;
      case selection_capture::Action::RemoveHighlight:
        items.push_back(I18N.get(StrId::STR_REMOVE_HIGHLIGHT));
        break;
#endif
      case selection_capture::Action::Close:
        items.push_back(I18N.get(StrId::STR_SELECTION_CLOSE));
        break;
      default:
        break;
    }
  }

  selectionForceFullRedraw = true;
  selectionPopup.show(StrId::STR_SELECT_TEXT, items, initialIndex, [this, actions](int idx) {
    if (idx < 0 || idx >= static_cast<int>(actions.size())) {
      requestUpdate();
      return;
    }
    const std::string text = selectedText();
    switch (actions[static_cast<size_t>(idx)]) {
#if ENABLE_DICTIONARY
      case selection_capture::Action::Dictionary: {
        exitSelectionMode();
        startActivityForResult(std::make_unique<DictionaryActivity>(renderer, mappedInput, text, text),
                               [this](const ActivityResult&) { requestUpdate(); });
        return;
      }
#endif
      case selection_capture::Action::Anki: {
        const auto [selLo, selHi] = selection::span(selModel);
        const std::string sentence = selection::sentenceSpan(selModel.words, selLo, selHi);
        std::string source = epub->getTitle();
        const std::string loc = selectionLocation();
        if (!loc.empty()) {
          source += ", ";
          source += loc;
        }
        selectionPreferredAction = selection_capture::Action::Anki;
        startActivityForResult(std::make_unique<AnkiAddActivity>(renderer, mappedInput, text, sentence, source),
                               [this](const ActivityResult&) { requestUpdate(); });
        return;
      }
      case selection_capture::Action::Close:
        exitSelectionMode();
        return;
#if ENABLE_ANNOTATIONS
      case selection_capture::Action::Highlight: {
        if (!section) {
          requestUpdate();
          return;
        }
        const auto [selLo, selHi] = selection::span(selModel);
        Annotation annotation;
        annotation.spineIndex = static_cast<uint16_t>(currentSpineIndex);
        annotation.page = static_cast<uint16_t>(section->currentPage);
        annotation.startWord = static_cast<uint16_t>(selLo);
        annotation.endWord = static_cast<uint16_t>(selHi);
        annotation.text = selection::joinSpan(selModel.words, selLo, selHi);
        const bool saved = selection_capture::executeHighlight(
            selection_capture::Action::Highlight, &annotation,
            [](const void* context) { return ANNOTATIONS.add(*static_cast<const Annotation*>(context)); });
        if (saved) {
          exitSelectionMode();
          return;
        }
        {
          RenderLock lock(*this);
          GUI.drawPopup(renderer, tr(STR_FAILED_LOWER));
          renderer.displayBuffer(HalDisplay::FAST_REFRESH);
        }
        delay(700);
        selectionForceFullRedraw = true;
        requestUpdate();
        return;
      }
      case selection_capture::Action::RemoveHighlight: {
        if (section) {
          const int removed =
              ANNOTATIONS.removeAt(static_cast<uint16_t>(currentSpineIndex),
                                   static_cast<uint16_t>(section->currentPage), static_cast<uint16_t>(selModel.cursor));
          if (removed > 0) {
            exitSelectionMode();
            return;
          }
        }
        selectionForceFullRedraw = true;
        requestUpdate();
        return;
      }
#endif
      case selection_capture::Action::BookNotes: {
        std::string path;
        const bool ok = NotesStore::appendHighlight(epub ? epub->getTitle() : "", selectionLocation(), text, &path);
        if (ok) {
          selectionPreferredAction = selection_capture::preferredAfterNotesSuccess();
        } else {
          selectionPreferredAction = selection_capture::preferredAfterNotesFailure();
        }
        {
          RenderLock lock(*this);
          if (ok) {
            GUI.drawPopup(renderer, path.c_str());
          } else {
            GUI.drawPopup(renderer, tr(STR_FAILED_LOWER));
          }
          renderer.displayBuffer(HalDisplay::FAST_REFRESH);
        }
        delay(700);
        requestUpdate();
        return;
      }
      default:
        requestUpdate();
        return;
    }
  });
  requestUpdate();
}

bool EpubReaderActivity::handleSelectionInput() {
  if (!selectionMode) {
    return false;
  }
  if (selectionPopup.handleInput(mappedInput, [this] { requestUpdate(); })) {
    return true;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    if (selection::stepBack(selModel)) {
      requestUpdate();
    } else {
      exitSelectionMode();
    }
    return true;
  }

  auto move = [&](int delta) {
    selection::move(selModel, delta);
    requestUpdate();
  };

  if (mappedInput.wasPressed(MappedInputManager::Button::Up) ||
      mappedInput.wasPressed(MappedInputManager::Button::Left)) {
    move(-1);
    return true;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Down) ||
      mappedInput.wasPressed(MappedInputManager::Button::Right)) {
    move(1);
    return true;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::PageBack)) {
    selectionTurnPage(false);
    return true;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::PageForward)) {
    selectionTurnPage(true);
    return true;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (!selModel.anchored) {
      selModel.anchored = true;  // anchor; further moves extend
      requestUpdate();
    } else {
      openSelectionActions();
    }
    return true;
  }
  return true;  // selection mode swallows all input
}

void EpubReaderActivity::drawSelectionRuns(const std::vector<selection::HighlightRect>& runs) const {
  auto* const frameBuffer = renderer.getFrameBuffer();
  const auto orientation = static_cast<selection::FrameOrientation>(renderer.getOrientation());
  for (const selection::HighlightRect& rect : runs) {
    selection::invertHighlightRect(frameBuffer, renderer.getBufferSize(), renderer.getDisplayWidth(),
                                   renderer.getDisplayHeight(), orientation, rect);
  }
}

void EpubReaderActivity::drawSelectionOverlay(const bool incremental) {
  const auto [lo, hi] = selection::span(selModel);
  if (!selection::buildHighlightRuns(selModel.words, lo, hi, selectionCurrentRuns)) {
    selectionForceFullRedraw = true;
    return;
  }

  bool drewIncrementally = false;
  if (incremental && selectionBaseSnapshot) {
    const auto status = selection::applyIncrementalSelectionOverlay(
        renderer.getFrameBuffer(), selectionBaseSnapshot.get(), renderer.getBufferSize(), renderer.getDisplayWidth(),
        renderer.getDisplayHeight(), static_cast<selection::FrameOrientation>(renderer.getOrientation()),
        selectionPreviousRuns, selectionCurrentRuns);
    drewIncrementally = status != selection::IncrementalDamageStatus::FullRedrawRequired;
  }
  if (!drewIncrementally) {
    if (selectionBaseSnapshot) {
      memcpy(renderer.getFrameBuffer(), selectionBaseSnapshot.get(), renderer.getBufferSize());
    }
    drawSelectionRuns(selectionCurrentRuns);
  }
  selectionPreviousRuns = selectionCurrentRuns;
  selectionOverlayInitialized = true;
  selectionForceFullRedraw = false;
}

#if ENABLE_ANNOTATIONS
void EpubReaderActivity::renderAnnotations(const Page& page, const int marginLeft, const int marginTop) const {
  const auto spineAnnotations = ANNOTATIONS.forSpine(static_cast<uint16_t>(currentSpineIndex));
  if (spineAnnotations.empty()) {
    return;
  }

  std::vector<selection::SelWord> words;
  collectSelectableWords(page, marginLeft, marginTop, words, false);
  if (words.empty()) {
    return;
  }
  const int count = static_cast<int>(words.size());
  const uint16_t currentPage = static_cast<uint16_t>(section->currentPage);
  constexpr size_t kMaxOffPageSlidesPerRender = 32;
  size_t offPageSlides = 0;
  bool warnedOffPageCap = false;
  bool hintsChanged = false;
  std::vector<const Annotation*> offPage;
  offPage.reserve(spineAnnotations.size());

  for (const Annotation* a : spineAnnotations) {
    if (a->page != currentPage) {
      offPage.push_back(a);
      continue;
    }

    int lo = a->startWord;
    int hi = a->endWord;
    // Hint indices are only trusted when the joined text still matches — a
    // relayout (font/margin change) shifts word indices.
    const bool anchored = selection::anchorByText(words, a->text, lo, hi, lo, hi);
    if (!anchored) {
      continue;
    }
    if (a->startWord != static_cast<uint16_t>(lo) || a->endWord != static_cast<uint16_t>(hi)) {
      if (ANNOTATIONS.updateHints(a, currentPage, static_cast<uint16_t>(lo), static_cast<uint16_t>(hi))) {
        hintsChanged = true;
      }
    }
    for (const selection::HighlightRect& rect : selection::buildHighlightRuns(words, lo, hi)) {
      renderer.invertRect(rect.x, rect.y, rect.w, rect.h);
    }
  }

  for (const Annotation* a : offPage) {
    if (offPageSlides >= kMaxOffPageSlidesPerRender) {
      if (!warnedOffPageCap) {
        LOG_WRN("ANN", "Skipping annotation re-anchor after %u off-page candidates",
                static_cast<unsigned>(kMaxOffPageSlidesPerRender));
        warnedOffPageCap = true;
      }
      continue;
    }
    offPageSlides++;

    int lo = a->startWord;
    int hi = a->endWord;
    bool unique = false;
    const int span = hi - lo;
    if (!selection::anchorByTextUnique(words, a->text, span, lo, hi, unique) || !unique) {
      continue;
    }
    if (a->page != currentPage || a->startWord != static_cast<uint16_t>(lo) ||
        a->endWord != static_cast<uint16_t>(hi)) {
      if (ANNOTATIONS.updateHints(a, currentPage, static_cast<uint16_t>(lo), static_cast<uint16_t>(hi))) {
        hintsChanged = true;
      }
    }
    for (const selection::HighlightRect& rect : selection::buildHighlightRuns(words, lo, hi)) {
      renderer.invertRect(rect.x, rect.y, rect.w, rect.h);
    }
  }
  if (hintsChanged) {
    ANNOTATIONS.saveToFile();
  }
}
#endif  // ENABLE_ANNOTATIONS
#endif  // ENABLE_TEXT_SELECTION

void EpubReaderActivity::showLoadingPopupTrampoline(void* ctx) {
  const auto* const self = static_cast<EpubReaderActivity*>(ctx);
  // The build that fires this callback may be holding a FrameBufferLoan, in
  // which case there is nothing to draw into and the panel is already showing
  // the popup this would have re-drawn.
  if (!self->renderer.hasFrameBuffer()) {
    return;
  }
  self->renderer.clearScreen();
  GUI.drawPopup(self->renderer, tr(STR_INDEXING));
}

ScreenshotInfo EpubReaderActivity::getScreenshotInfo() const {
  ScreenshotInfo info;
  info.readerType = ScreenshotInfo::ReaderType::Epub;
  if (epub) {
    snprintf(info.title, sizeof(info.title), "%s", epub->getTitle().c_str());
    info.spineIndex = currentSpineIndex;
  }
  if (section) {
    info.currentPage = section->currentPage + 1;
    info.totalPages = section->pageCount;
    if (epub && epub->getBookSize() > 0 && section->pageCount > 0) {
      const float chapterProgress = static_cast<float>(section->currentPage) / static_cast<float>(section->pageCount);
      info.progressPercent = roundPercent(epub->calculateProgress(currentSpineIndex, chapterProgress) * 100.0f);
    }
  }
  return info;
}

#if ENABLE_READING_STATS
void EpubReaderActivity::setBookCompleted(bool isCompleted) {
  if (!epub || stats.isCompleted == isCompleted) {
    return;
  }

  stats.isCompleted = isCompleted;
  if (isCompleted) {
    completionPromptShown = true;
    if (SETTINGS.moveFinishedToReadFolder && epub->getPath().rfind("/Read/", 0) != 0) {
      pendingReadFolderMove = true;
    }
  } else {
    pendingReadFolderMove = false;
  }
  ReadingStatsStore::getInstance().updateProgress(epub->getCachePath(), stats.isCompleted ? 100 : 0, stats.isCompleted);
  globalStats = GlobalReadingStats::load();
}

void EpubReaderActivity::moveReadFolder(ReadFolderMoveParams* params) {
  const size_t lastSlash = params->epubPath.rfind('/');
  const std::string filename =
      (lastSlash != std::string::npos) ? params->epubPath.substr(lastSlash + 1) : params->epubPath;

  Storage.mkdir("/Read");
  std::string dstEpubPath = "/Read/" + filename;
  if (Storage.exists(dstEpubPath.c_str())) {
    const size_t dotPos = filename.rfind('.');
    const std::string base = (dotPos != std::string::npos) ? filename.substr(0, dotPos) : filename;
    const std::string ext = (dotPos != std::string::npos) ? filename.substr(dotPos) : "";
    int suffix = 2;
    do {
      dstEpubPath = "/Read/" + base + " (" + std::to_string(suffix) + ")" + ext;
      suffix++;
    } while (Storage.exists(dstEpubPath.c_str()) && suffix < 100);
  }

  LOG_INF("ERS", "Moving epub: %s -> %s", params->epubPath.c_str(), dstEpubPath.c_str());

  if (!Storage.rename(params->epubPath.c_str(), dstEpubPath.c_str())) {
    LOG_ERR("ERS", "Failed to move book to 'Read' folder");
    snprintf(APP_STATE.pendingAlertTitle, sizeof(APP_STATE.pendingAlertTitle), "%s", tr(STR_MOVE_TO_READ_FAILED_TITLE));
    snprintf(APP_STATE.pendingAlertBody, sizeof(APP_STATE.pendingAlertBody), tr(STR_MOVE_TO_READ_FAILED_BODY),
             params->title.c_str());
    APP_STATE.hasPendingAlert.store(true, std::memory_order_release);
    return;
  }

  const std::string oldCachePath = params->cachePath;
  const std::string newCachePath = BookCachePath::build("/.crosspoint", "epub_", dstEpubPath);
  if (!oldCachePath.empty() && Storage.exists(oldCachePath.c_str())) {
    if (!Storage.rename(oldCachePath.c_str(), newCachePath.c_str())) {
      LOG_ERR("ERS", "Failed to rename cache dir %s -> %s (non-fatal)", oldCachePath.c_str(), newCachePath.c_str());
    }
  }

  RECENT_BOOKS.updatePath(params->epubPath, dstEpubPath, oldCachePath, newCachePath);

  if (APP_STATE.openEpubPath == params->epubPath) {
    APP_STATE.openEpubPath = dstEpubPath;
    APP_STATE.saveToFile();
  }

  LOG_INF("ERS", "Move to /Read/ complete");
}
#endif  // ENABLE_READING_STATS
