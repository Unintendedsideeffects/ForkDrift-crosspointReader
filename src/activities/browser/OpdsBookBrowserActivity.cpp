#include "OpdsBookBrowserActivity.h"

#include <Epub.h>
#include <FeatureFlags.h>
#include <FontCacheManager.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <OpdsStream.h>
#include <OpenSearchParser.h>
#include <WiFi.h>

#include <algorithm>
#include <iterator>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "SpiBusMutex.h"
#include "activities/network/WifiSelectionActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/UITheme.h"
#include "core/features/KoreaderOpdsBridge.h"
#include "core/registries/HeapReclaimRegistry.h"
#include "fontIds.h"
#include "network/background/BackgroundWifiService.h"
#include "network/http/FetchFailure.h"
#include "network/http/HttpDownloader.h"
#include "util/CoverArrivalQueue.h"
#include "util/LibraryShelfStore.h"
#include "util/OpdsDownloadFolder.h"
#include "util/OpdsFilename.h"
#include "util/UrlUtils.h"

namespace {
// Rows per page for side-button page jumps; must match what GUI.drawList shows
// for the same content rect (header + button hints, no subtitles).
int pageItems(const GfxRenderer& renderer) {
  return UITheme::getNumberOfItemsPerPage(renderer, true, false, true, false);
}

StrId messageForFetchReason(const http_fetch::Reason reason) {
  switch (reason) {
    case http_fetch::Reason::Ok:
    case http_fetch::Reason::Connect:
    case http_fetch::Reason::TlsHandshake:
    case http_fetch::Reason::HttpStatus:
    case http_fetch::Reason::Aborted:
    case http_fetch::Reason::Unknown:
    // The server stopped sending part-way: nothing was wrong with what arrived.
    case http_fetch::Reason::IncompleteBody:
      return StrId::STR_FETCH_FEED_FAILED;
    case http_fetch::Reason::LowMemory:
    case http_fetch::Reason::AllocationFailure:
      return StrId::STR_MEMORY_ERROR;
    case http_fetch::Reason::Authentication:
      return StrId::STR_OPDS_AUTH_REQUIRED;
    case http_fetch::Reason::InvalidXml:
      return StrId::STR_PARSE_FEED_FAILED;
  }
  return StrId::STR_FETCH_FEED_FAILED;
}

// Href sentinel marking the synthetic "Sync" row prepended to the cached catalog
// (a NAVIGATION entry the Confirm handler special-cases instead of fetching). The
// control char keeps it from ever colliding with a real OPDS href.
constexpr const char* kSyncSentinelHref = "\x01opds-sync";

// Long-press threshold for Confirm = SYNC.
constexpr unsigned long kSyncLongPressMs = 600;
constexpr unsigned long GO_HOME_MS = 1000;

OpdsFilename::Format configuredOpdsFilenameFormat() {
  return SETTINGS.opdsFilenameFormat == CrossPointSettings::OPDS_FILENAME_TITLE_AUTHOR
             ? OpdsFilename::Format::TitleAuthor
             : OpdsFilename::Format::AuthorTitle;
}
}  // namespace

void OpdsBookBrowserActivity::onEnter() {
  Activity::onEnter();

  if (BG_WIFI.isPendingOrRunning()) {
    BG_WIFI.stop(true);
  }

  entries.clear();
  navigationHistory.clear();
  searchTemplate = "";
  searchDescriptionUrl.clear();
  currentPath = "";
  selectorIndex = 0;
  consumeConfirm = false;
  consumeBack = false;
  errorMessage.clear();
  pendingAction = PendingAction::None;
  showingCachedCatalog = false;
  catalogTruncated = false;
  confirmPressStartMs = 0;

  // Cache-first (plan 023 Phase 1): if the root shelf for this server is persisted,
  // render it offline immediately — no WiFi on enter. The user connects explicitly
  // via SYNC, or implicitly when acting on an entry (connect-on-demand). With no
  // cache, fall back to the original online flow.
  if (loadCachedCatalog()) {
    // Already online (e.g. WiFi still up from a prior action / background service):
    // refresh the live catalog immediately instead of presenting a stale offline
    // shelf that looks inert until the user discovers the Sync affordance. This is
    // the common "opened Library, it never loaded" case. isOnline() only checks an
    // existing connection — it never initiates one — so there is no surprise WiFi
    // prompt on enter; when offline we still fall through to the cached shelf.
    if (isOnline()) {
      syncCatalog();
      return;
    }
    showingCachedCatalog = true;
    state = BrowserState::BROWSING;
    statusMessage.clear();
    requestUpdate();
    return;
  }

  state = BrowserState::CHECK_WIFI;
  statusMessage = tr(STR_CHECKING_WIFI);
  requestUpdate();
  checkAndConnectWifi();
}

void OpdsBookBrowserActivity::onExit() {
  Activity::onExit();
  entries.clear();
  navigationHistory.clear();
  recoverHeapAfterWifi("OPDS");
}

void OpdsBookBrowserActivity::loop() {
  if (state == BrowserState::WIFI_SELECTION || state == BrowserState::SEARCH_INPUT) {
    return;
  }

  if (consumeConfirm && mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    consumeConfirm = false;
    return;
  }
  if (consumeBack && mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    consumeBack = false;
    return;
  }

  if (state == BrowserState::ERROR) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      if (WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
        state = BrowserState::LOADING;
        statusMessage = tr(STR_LOADING);
        requestUpdate();
        fetchFeed(currentPath);
      } else {
        launchWifiSelection();
      }
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      navigateBack();
    }
    return;
  }

  if (state == BrowserState::CHECK_WIFI || state == BrowserState::LOADING) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      state == BrowserState::CHECK_WIFI ? onGoHome() : navigateBack();
    }
    return;
  }

  if (state == BrowserState::DOWNLOADING) return;

  if (state == BrowserState::BROWSING) {
    if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
      confirmPressStartMs = millis();
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      const bool longPress = confirmPressStartMs != 0 && (millis() - confirmPressStartMs) >= kSyncLongPressMs;
      confirmPressStartMs = 0;
      if (longPress) {
        syncCatalog();  // long-press Confirm = SYNC (connect + refresh), from any row
      } else if (!entries.empty()) {
        const auto& entry = entries[selectorIndex];
        if (entry.type == OpdsEntryType::NAVIGATION && entry.href == kSyncSentinelHref) {
          syncCatalog();  // the synthetic "Sync" row
        } else if (entry.type == OpdsEntryType::BOOK) {
          downloadBook(entry);
        } else {
          navigateToEntry(entry);
        }
      }
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      navigateBack();
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
      if (canSearch() && selectorIndex == 0) launchSearch();
    }

    if (!entries.empty()) {
      buttonNavigator.onNextRelease([this] {
        selectorIndex = ButtonNavigator::nextIndex(selectorIndex, entries.size());
        requestUpdate();
      });
      buttonNavigator.onPreviousRelease([this] {
        selectorIndex = ButtonNavigator::previousIndex(selectorIndex, entries.size());
        requestUpdate();
      });
      buttonNavigator.onNextContinuous([this] {
        selectorIndex = ButtonNavigator::nextPageIndex(selectorIndex, entries.size(), pageItems(renderer));
        requestUpdate();
      });
      buttonNavigator.onPreviousContinuous([this] {
        selectorIndex = ButtonNavigator::previousPageIndex(selectorIndex, entries.size(), pageItems(renderer));
        requestUpdate();
      });
    }
  }
}

void OpdsBookBrowserActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();

  const auto& metrics = UITheme::getInstance().getMetrics();
  // Show server name in header if available, otherwise generic title. A
  // truncated catalog is flagged in the header's subtitle slot.
  const char* headerTitle = server.name.empty() ? tr(STR_OPDS_BROWSER) : server.name.c_str();
  const bool showTruncated = state == BrowserState::BROWSING && catalogTruncated && !entries.empty();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, headerTitle,
                 showTruncated ? tr(STR_CATALOG_TRUNCATED) : nullptr);

  if (state == BrowserState::CHECK_WIFI || state == BrowserState::LOADING) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, statusMessage.c_str());
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }

  if (state == BrowserState::ERROR) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 20, tr(STR_ERROR_MSG));
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 + 10, errorMessage.c_str());
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_RETRY), "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }

  if (state == BrowserState::DOWNLOADING) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 40, tr(STR_DOWNLOADING));
    auto title = renderer.truncatedText(UI_10_FONT_ID, statusMessage.c_str(), pageWidth - 40);
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 10, title.c_str());
    if (downloadTotal > 0) {
      GUI.drawProgressBar(renderer, Rect{50, pageHeight / 2 + 20, pageWidth - 100, 20}, downloadProgress,
                          downloadTotal);
    }
    renderer.displayBuffer();
    return;
  }

  const char* confirmLabel =
      (!entries.empty() && entries[selectorIndex].type == OpdsEntryType::BOOK) ? tr(STR_DOWNLOAD) : tr(STR_OPEN);
  const char* searchLabel = (canSearch() && selectorIndex == 0) ? tr(STR_SEARCH) : tr(STR_DIR_UP);
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), confirmLabel, searchLabel, tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  if (entries.empty()) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, tr(STR_NO_ENTRIES));
  } else {
    const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
    const int contentHeight = pageHeight - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing;
    GUI.drawList(
        renderer, Rect{0, contentTop, pageWidth, contentHeight}, static_cast<int>(entries.size()), selectorIndex,
        [this](int index) {
          const auto& entry = entries[index];
          if (entry.type != OpdsEntryType::BOOK || entry.author.empty()) return entry.title;
          return entry.title + " - " + entry.author;
        },
        nullptr,
        [this](int index) { return entries[index].type == OpdsEntryType::NAVIGATION ? UIIcon::Folder : UIIcon::Book; });
  }
  renderer.displayBuffer();
}

void OpdsBookBrowserActivity::fetchFeed(const std::string& path) {
  if (server.url.empty()) {
    state = BrowserState::ERROR;
    errorMessage = tr(STR_NO_SERVER_URL);
    requestUpdate();
    return;
  }

  const auto creds = core::effectiveOpdsCredentials(server);
  std::string url = (path.find("http") == 0) ? path : UrlUtils::buildUrl(server.url, path);

  {
    RenderLock lock;
    if (auto* fontCache = renderer.getFontCacheManager()) {
      fontCache->clearCache();
    }
  }
  // cppcheck-suppress knownConditionTrueFalse
  if (!core::HeapReclaimRegistry::empty()) {
    core::HeapReclaimRegistry::releaseAll();
  }

  logSerial.printf("[%lu] [OPDS] Catalog GET\n", static_cast<unsigned long>(millis()));
  catalogTruncated = false;
  OpdsParser parser;
  http_fetch::Result fetch;
  {
    OpdsParserStream stream{parser};
    fetch = HttpDownloader::fetchUrlResult(url, stream, creds.username, creds.password, true,
                                           server.customHeaders.data(), OpdsServer::MAX_CUSTOM_HEADERS);
    if (!fetch.ok()) {
      LOG_WRN("OPDS", "Catalog GET failed: %s", http_fetch::reasonName(fetch.reason));
      state = BrowserState::ERROR;
      errorMessage = I18N.get(messageForFetchReason(fetch.reason));
      requestUpdate();
      return;
    }
  }

  const http_fetch::Reason parseReason =
      http_fetch::classifyParse(parser.error(), parser.truncated(), parser.getEntries().size());
  if (parseReason != http_fetch::Reason::Ok) {
    state = BrowserState::ERROR;
    errorMessage = I18N.get(messageForFetchReason(parseReason));
    requestUpdate();
    return;
  }

  catalogTruncated = parser.truncated();
  if (catalogTruncated) {
    // LOG_ERR (not LOG_DBG): this must be visible in default/release builds,
    // not just LOG_LEVEL>=2 debug builds -- otherwise it's exactly the "silent"
    // truncation the caps below are meant to stop being silent about.
    LOG_ERR("OPDS", "Feed truncated (entry-count or body-size cap); showing partial catalog");
  }

  searchTemplate = parser.getSearchTemplate();
  searchDescriptionUrl.clear();
  if (searchTemplate.empty()) {
    // OPDS 1.2 / OpenSearch: the feed pointed at a description document rather
    // than inlining a {searchTerms} template. Remember where it is and resolve it
    // when the user searches (see searchDescriptionUrl). Skipped entirely on OPDS
    // 1.1 servers (no description URL).
    const std::string& descRef = parser.getSearchDescriptionUrl();
    if (!descRef.empty()) {
      searchDescriptionUrl = (descRef.find("http") == 0) ? descRef : UrlUtils::buildUrl(url, descRef);
    }
  }
  const auto& nextUrl = parser.getNextPageUrl();
  const auto& prevUrl = parser.getPrevPageUrl();
  entries = std::move(parser).getEntries();
  logSerial.printf("[%lu] [OPDS] Catalog parsed: %u entries\n", static_cast<unsigned long>(millis()),
                   static_cast<unsigned>(entries.size()));

  const auto& servers = OPDS_STORE.getServers();
  const bool isRootFeed = navigationHistory.empty() && path.empty();
  const bool isFirstServer = !servers.empty() && (server.url == servers[0].url || server.name == servers[0].name);
  if (isRootFeed && isFirstServer) {
    std::vector<LibraryShelfEntry> shelfEntries;
    shelfEntries.reserve(6);
    for (const auto& entry : entries) {
      if (entry.type != OpdsEntryType::BOOK) {
        continue;
      }
      shelfEntries.push_back({entry.title, entry.author, entry.href});
      if (shelfEntries.size() >= 6) {
        break;
      }
    }
    SpiBusMutex::Guard guard;
    LIBRARY_SHELF.replaceEntries(server.name, std::move(shelfEntries));
  }

  if (!prevUrl.empty()) {
    entries.insert(entries.begin(), OpdsEntry{OpdsEntryType::NAVIGATION, tr(STR_PREV_PAGE), "", prevUrl, ""});
  }
  if (!nextUrl.empty()) {
    entries.push_back(OpdsEntry{OpdsEntryType::NAVIGATION, tr(STR_NEXT_PAGE), "", nextUrl, ""});
  }

  selectorIndex = 0;
  state = entries.empty() ? BrowserState::ERROR : BrowserState::BROWSING;
  if (entries.empty()) errorMessage = tr(STR_NO_ENTRIES);
  requestUpdate();
}

void OpdsBookBrowserActivity::navigateToEntry(const OpdsEntry& entry) {
  if (deferUntilOnline(PendingAction::Navigate, entry, "")) {
    return;  // connect on demand, then re-run from onWifiSelectionComplete
  }
  navigationHistory.push_back(currentPath);
  // Resolve to a full URL so sub-sub-navigation retains parent path context
  const std::string feedUrl = UrlUtils::buildUrl(server.url, currentPath);
  currentPath = UrlUtils::buildUrl(feedUrl, entry.href);

  state = BrowserState::LOADING;
  statusMessage = tr(STR_LOADING);
  entries.clear();
  selectorIndex = 0;
  requestUpdate(true);
  fetchFeed(currentPath);
}

void OpdsBookBrowserActivity::navigateBack() {
  if (navigationHistory.empty() || mappedInput.getHeldTime() >= GO_HOME_MS) {
    onGoHome();
  } else {
    currentPath = navigationHistory.back();
    navigationHistory.pop_back();
    state = BrowserState::LOADING;
    statusMessage = tr(STR_LOADING);
    entries.clear();
    selectorIndex = 0;
    requestUpdate();
    fetchFeed(currentPath);
  }
}

void OpdsBookBrowserActivity::downloadBook(const OpdsEntry& book) {
  if (deferUntilOnline(PendingAction::Download, book, "")) {
    return;  // connect on demand, then re-run from onWifiSelectionComplete
  }
  state = BrowserState::DOWNLOADING;
  statusMessage = book.title;
  downloadProgress = downloadTotal = 0;
  requestUpdate(true);

  // Build full download URL relative to the current feed, not the root server URL
  const std::string feedUrl = UrlUtils::buildUrl(server.url, currentPath);
  std::string downloadUrl = UrlUtils::buildUrl(feedUrl, book.href);
  std::string folder;
  if (!OpdsDownloadFolder::normalize(OpdsDownloadFolder::effective(server.downloadFolder, "/"), folder)) {
    state = BrowserState::ERROR;
    errorMessage = tr(STR_DOWNLOAD_FAILED);
    requestUpdate();
    return;
  }
  std::string filename = folder;
  if (filename != "/") {
    filename += '/';
  }
  filename += OpdsFilename::format(book.title, book.author, configuredOpdsFilenameFormat(), ".epub");
  LOG_DBG("OPDS", "Downloading: %s -> %s", downloadUrl.c_str(), filename.c_str());

  const std::string dir = FsHelpers::extractFolderPath(filename);
  if (dir != "/" && !Storage.mkdir(dir.c_str()) && !Storage.exists(dir.c_str())) {
    state = BrowserState::ERROR;
    errorMessage = tr(STR_DOWNLOAD_FAILED);
    requestUpdate();
    return;
  }

  const auto creds = core::effectiveOpdsCredentials(server);
  const auto result = HttpDownloader::downloadToFile(
      downloadUrl, filename,
      [this](const size_t downloaded, const size_t total) {
        downloadProgress = downloaded;
        downloadTotal = total;
        requestUpdate(true);
      },
      nullptr, creds.username, creds.password, server.customHeaders.data(), OpdsServer::MAX_CUSTOM_HEADERS);

  if (result == HttpDownloader::OK) {
#if ENABLE_EPUB_SUPPORT
    Epub epub(filename, "/.crosspoint");
    // Re-downloading a book the user already has must not reset their place.
    epub.clearRenderCache();
    CoverArrivalQueue::instance().push(filename);
#endif
    state = BrowserState::BROWSING;
  } else {
    state = BrowserState::ERROR;
    errorMessage = tr(STR_DOWNLOAD_FAILED);
  }
  requestUpdate();
}

http_fetch::Reason OpdsBookBrowserActivity::resolveSearchTemplate() {
  // One resolved template per description URL for the rest of the boot, so the
  // extra TLS round trip is paid at most once rather than on every search.
  static std::string resolvedFor;
  static std::string resolvedTemplate;
  if (!resolvedFor.empty() && resolvedFor == searchDescriptionUrl) {
    searchTemplate = resolvedTemplate;
    return http_fetch::Reason::Ok;
  }

  // cppcheck-suppress knownConditionTrueFalse
  if (!core::HeapReclaimRegistry::empty()) {
    core::HeapReclaimRegistry::releaseAll();
  }
  const auto creds = core::effectiveOpdsCredentials(server);
  std::string descDoc;
  const http_fetch::Result fetch =
      HttpDownloader::fetchUrlResult(searchDescriptionUrl, descDoc, creds.username, creds.password, true,
                                     server.customHeaders.data(), OpdsServer::MAX_CUSTOM_HEADERS);
  if (!fetch.ok()) {
    return fetch.reason;
  }
  searchTemplate = OpenSearchParser::extractSearchTemplate(descDoc);
  if (searchTemplate.empty()) {
    return http_fetch::Reason::InvalidXml;
  }
  LOG_DBG("OPDS", "OpenSearch search template: %s", searchTemplate.c_str());
  resolvedFor = searchDescriptionUrl;
  resolvedTemplate = searchTemplate;
  return http_fetch::Reason::Ok;
}

void OpdsBookBrowserActivity::launchSearch() {
  consumeConfirm = true;
  state = BrowserState::SEARCH_INPUT;
  requestUpdate();

  auto keyboard = std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_SEARCH));
  startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
    state = BrowserState::BROWSING;
    if (!result.isCancelled) {
      performSearch(std::get<KeyboardResult>(result.data).text);
    } else {
      requestUpdate();
    }
  });
}

void OpdsBookBrowserActivity::performSearch(const std::string& query) {
  if (query.empty() || !canSearch()) {
    state = BrowserState::BROWSING;
    requestUpdate();
    return;
  }
  if (deferUntilOnline(PendingAction::Search, OpdsEntry{}, query)) {
    return;  // connect on demand, then re-run from onWifiSelectionComplete
  }
  if (searchTemplate.empty()) {
    const http_fetch::Reason reason = resolveSearchTemplate();
    if (reason != http_fetch::Reason::Ok) {
      state = BrowserState::ERROR;
      errorMessage = I18N.get(messageForFetchReason(reason));
      requestUpdate();
      return;
    }
  }

  auto urlEncode = [](const std::string& s) {
    std::string out;
    out.reserve(s.size() * 3);
    for (unsigned char c : s) {
      if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
        out += static_cast<char>(c);
      else {
        char buf[4];
        snprintf(buf, sizeof(buf), "%%%02X", c);
        out += buf;
      }
    }
    return out;
  };

  std::string url = searchTemplate;
  const std::string placeholder = "{searchTerms}";
  const size_t pos = url.find(placeholder);
  if (pos != std::string::npos) url.replace(pos, placeholder.length(), urlEncode(query));

  // Strip remaining optional parameters {name?}
  size_t startPos = 0;
  while ((startPos = url.find('{', startPos)) != std::string::npos) {
    size_t endPos = url.find('}', startPos);
    if (endPos != std::string::npos) {
      if (endPos > startPos + 1 && url[endPos - 1] == '?') {
        url.erase(startPos, endPos - startPos + 1);
      } else {
        startPos = endPos + 1;
      }
    } else {
      break;
    }
  }

  // Tidy dangling '&'/'?' separators left by emptied params
  size_t qPos = url.find('?');
  if (qPos != std::string::npos) {
    std::string queryStr = url.substr(qPos + 1);
    std::string baseUrl = url.substr(0, qPos);
    std::vector<std::string> params;
    size_t scanPos = 0;
    while (true) {
      size_t nextAmp = queryStr.find('&', scanPos);
      std::string param =
          (nextAmp == std::string::npos) ? queryStr.substr(scanPos) : queryStr.substr(scanPos, nextAmp - scanPos);
      bool isEmpty = false;
      if (param.empty()) {
        isEmpty = true;
      } else {
        size_t eqPos = param.find('=');
        if (eqPos != std::string::npos) {
          if (eqPos == param.size() - 1) {
            isEmpty = true;
          }
        }
      }
      if (!isEmpty) {
        params.push_back(param);
      }
      if (nextAmp == std::string::npos) break;
      scanPos = nextAmp + 1;
    }
    std::string newQuery;
    for (const auto& p : params) {
      if (!newQuery.empty()) newQuery += "&";
      newQuery += p;
    }
    if (!newQuery.empty()) {
      url = baseUrl + "?" + newQuery;
    } else {
      url = baseUrl;
    }
  }

  while (url.find("&&") != std::string::npos) {
    url.replace(url.find("&&"), 2, "&");
  }
  while (url.find("?&") != std::string::npos) {
    url.replace(url.find("?&"), 2, "?");
  }
  if (!url.empty() && url.back() == '&') {
    url.pop_back();
  }
  if (!url.empty() && url.back() == '?') {
    url.pop_back();
  }

  navigationHistory.push_back(currentPath);
  currentPath = url;

  state = BrowserState::LOADING;
  statusMessage = tr(STR_LOADING);
  requestUpdate(true);
  fetchFeed(url);
}

void OpdsBookBrowserActivity::checkAndConnectWifi() {
  if (WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
    state = BrowserState::LOADING;
    statusMessage = tr(STR_LOADING);
    requestUpdate();
    fetchFeed(currentPath);
    return;
  }
  launchWifiSelection();
}

void OpdsBookBrowserActivity::launchWifiSelection() {
  state = BrowserState::WIFI_SELECTION;
  requestUpdate();

  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) { onWifiSelectionComplete(!result.isCancelled); });
}

void OpdsBookBrowserActivity::onWifiSelectionComplete(const bool connected) {
  if (!connected) {
    pendingAction = PendingAction::None;
    state = BrowserState::ERROR;
    errorMessage = tr(STR_WIFI_CONN_FAILED);
    requestUpdate();
    return;
  }

  // Now online — run whatever action was deferred for connect-on-demand. Copy the
  // params out first: the action methods mutate `entries`/state and re-enter cleanly.
  const PendingAction action = pendingAction;
  pendingAction = PendingAction::None;
  switch (action) {
    case PendingAction::Download: {
      const OpdsEntry book = pendingEntry;
      downloadBook(book);
      break;
    }
    case PendingAction::Navigate: {
      const OpdsEntry entry = pendingEntry;
      navigateToEntry(entry);
      break;
    }
    case PendingAction::Search: {
      const std::string query = pendingQuery;
      performSearch(query);
      break;
    }
    case PendingAction::None:
    default:
      // Initial connect / SYNC refresh: (re)load the current path (root for SYNC).
      state = BrowserState::LOADING;
      statusMessage = tr(STR_LOADING);
      requestUpdate(true);
      fetchFeed(currentPath);
      break;
  }
}

bool OpdsBookBrowserActivity::isOnline() const {
  return WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0);
}

bool OpdsBookBrowserActivity::loadCachedCatalog() {
  // Only the first configured server's root shelf is persisted (matches fetchFeed's
  // write guard), so only offer the cache for that server.
  const auto& servers = OPDS_STORE.getServers();
  const bool isFirstServer = !servers.empty() && (server.url == servers[0].url || server.name == servers[0].name);
  if (!isFirstServer) {
    return false;
  }
  const std::vector<LibraryShelfEntry> shelf = LIBRARY_SHELF.getSnapshot();
  if (shelf.empty()) {
    return false;
  }
  entries.clear();
  entries.reserve(shelf.size() + 1);
  // Synthetic "Sync" row at the top = the menu-item SYNC affordance (long-press
  // Confirm does the same from any row). It is a NAVIGATION entry the Confirm
  // handler special-cases via its sentinel href instead of fetching.
  entries.push_back(OpdsEntry{OpdsEntryType::NAVIGATION, tr(STR_SYNC), "", kSyncSentinelHref, ""});
  std::transform(shelf.begin(), shelf.end(), std::back_inserter(entries), [](const LibraryShelfEntry& e) {
    return OpdsEntry{OpdsEntryType::BOOK, e.title, e.author, e.href, ""};
  });
  selectorIndex = 0;
  return true;
}

void OpdsBookBrowserActivity::syncCatalog() {
  // SYNC = connect-on-demand, then force-refresh the root catalog.
  showingCachedCatalog = false;
  navigationHistory.clear();
  currentPath = "";
  selectorIndex = 0;
  if (deferUntilOnline(PendingAction::None, OpdsEntry{}, "")) {
    return;  // refresh happens after WiFi connects (onWifiSelectionComplete, None branch)
  }
  state = BrowserState::LOADING;
  statusMessage = tr(STR_LOADING);
  entries.clear();
  requestUpdate(true);
  fetchFeed("");
}

bool OpdsBookBrowserActivity::deferUntilOnline(const PendingAction action, const OpdsEntry& entry,
                                               const std::string& query) {
  if (isOnline()) {
    return false;
  }
  pendingAction = action;
  pendingEntry = entry;
  pendingQuery = query;
  launchWifiSelection();
  return true;
}
