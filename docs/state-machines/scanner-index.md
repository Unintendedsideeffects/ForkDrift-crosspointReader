# Long-lived state index (scanner + write-site review)

Generated 2026-11-06/07 by a brace-aware C++ scanner and a write-site index, then reviewed owner by owner. The evidence files it cites (`transitions_*.txt`, `*.tsv`) were session scratch and are not committed; re-derive them with the method in [README.md](README.md).

## Firmware

Scope: every .c/.cpp/.h/.hpp under crosspoint-reader/{src,lib,include,open-x4-sdk} (1,228 files incl. test/, which is excluded from candidates). 5,430 long-lived variables (members, namespace/file-scope, function-local statics). Generated fonts and I18nStrings: 0 mutable variables.

## Candidate owners (>=2 control fields, or any mode/pending/task field): 232

- **IM** Implicit state machine: 59
- **HY** Hybrid: explicit enum + hidden flags: 29
- **PA** Streaming parser/decoder context (implicit, per-parse): 15
- **EX** Explicit enum machine (no hidden extra state): 9
- **DA** Value / config / DTO / policy input (no transitions): 78
- **ST** Statistics counters only: 5
- **LK** Lock / RAII guard / init-only: 10
- **AR** Scanner artifact (functions, not state): 8
- **DD** Dead duplicate state: 1
- **VE** Vendored third-party library: 18

### IM — Implicit state machine (59)

| # | File | Owner | Control fields |
|---|---|---|---|
| 1 | `src/activities/reader/EpubReaderActivity.h` | `EpubReaderActivity` | nextPageNumber pendingPageJump pendingAnchor pagesUntilFullRefresh cachedChapterTotalPageCount cachedVisibleTextOffset lastPageTurnTime pendingPercentJump pendi |
| 4 | `src/CrossPointState.h` | `CrossPointState` | instance pendingScreenshot pendingBookmarkSpine pendingBookmarkProgress pendingHomeFullRefresh lastSleepImage wifiAutoConnectWaitingForNewCredential readerActiv |
| 5 | `src/features/terminus_sleep/RefreshEvidence.h` | `RefreshEvidence` | timerWakeCount completedCycleCount wifiSuccessCount fetchSuccessCount renderSuccessCount verificationTargetCompletedCycleCount verificationRendezvousCount lastC |
| 6 | `src/activities/home/HomeActivity.h` | `HomeActivity` | hasBookmarks recentsLoading recentsLoaded inButtonGrid firstRenderDone hasOpdsServers hasCoverImage hasContinueReading updateRequired lastCarouselBookIndex caro |
| 11 | `src/MappedInputManager.h` | `MappedInputManager` | wasPressed wasReleased readerMode suppressBackRelease suppressConfirmRelease pendingPowerReleaseMs doubleTapReadyMs pendingPowerRelease doubleTapReady powerRele |
| 16 | `src/util/BookSettingsOverride.h` | `BookSettingsOverride` | enabled hasFontFamily hasFontSize hasLineSpacing hasScreenMargin hasParagraphAlignment hasExtraParagraphSpacing hasForceParagraphIndents hasHyphenation hasTextA |
| 18 | `lib/EpdFont/SdCardFont.h` | `PerStyle` | intervalsAreBmp16 ligaturesLoaded kernBlockIndexReady miniIntervalCount miniGlyphCount miniKernLeftEntryCount miniKernRightEntryCount miniKernLeftClassCount min |
| 22 | `src/network/server/CrossPointWebServer.h` | `CrossPointWebServer` | running apMode mdnsStarted requestCount udpActive wsUploadStartTime wsUploadInProgress wsUploadOwnerValid wsLastCompleteAt |
| 28 | `open-x4-sdk/libs/display/EInkDisplay/include/EInkDisplay.h` | `EInkDisplay` | _x3Mode _x3RedRamSynced _x3GrayState _x3ForceFullSyncNext isScreenOn customLutActive inGrayscaleMode drawGrayscale |
| 32 | `src/activities/reader/ReadingStatsStore.h` | `ReadingStatsStore` | activeSession sessionStartMs lastActivityMs activeAccumulatedMs loaded dirty lastSaveMs |
| 35 | `src/features/terminus_sleep/Registration.cpp` | `ns:<anon-ns>` | trmnlLastAttemptMs trmnlHaveAttempted fetchTaskRunning fetchTaskResult fetchTaskRetryAfterMs forcedFetchRequested fetchDeferDeadlineMs |
| 43 | `lib/miniz/src/InflateStream.h` | `InflateStream` | init pendingStart pendingLen inputExhausted zlibWrapped finished |
| 46 | `src/activities/reader/TxtReaderActivity.h` | `TxtReaderActivity` | displayTaskHandle exitTaskRequested taskHasExited pagesUntilFullRefresh initialized loadPageAtOffset |
| 49 | `src/util/TimeSync.cpp` | `ns:<anon-ns>` | gPersistedTimeUntrusted syncTaskRunning syncRequested pendingResult consecutiveFailures lastWifiConnected |
| 50 | `lib/Epub/Epub/BookMetadataCache.h` | `BookMetadataCache` | spineCount tocCount loaded buildMode hasDeflatedEntries |
| 52 | `lib/hal/HalPowerManager.h` | `HalPowerManager` | isLowPower lockCount _batteryUseI2C _batteryLastPollMs modeMutex |
| 53 | `src/activities/reader/MarkdownReaderActivity.h` | `MarkdownReaderActivity` | useAstRenderer pagesUntilFullRefresh htmlReady astReady hasSavedPage |
| 54 | `src/activities/reader/ReaderInputPolicy.h` | `PhysicalConfirmTracker` | wasPressed pressStartMs releasedThisFrame releaseDurationMs consumed |
| 56 | `src/activities/reader/XtcReaderActivity.h` | `XtcReaderActivity` | displayTaskHandle exitTaskRequested taskHasExited renderInProgress pagesUntilFullRefresh |
| 57 | `src/main.cpp` | `loop` | lastMemPrint screenshotButtonsReleased screenshotComboActive bgServerWasRunning wasReading |
| 59 | `src/network/http/BufferedHttpUpload.h` | `BufferedHttpUploadSession` | uploadSuccess targetExisted uploadStartTime totalWriteTime writeCount |
| 60 | `src/network/wifi/BleWifiProvisioner.h` | `BleWifiProvisioner` | stateMutex running credentialsReady pendingSsid pendingPassword |
| 67 | `lib/Xtc/Xtc/XtcParser.h` | `XtcParser` | m_isOpen m_bitDepth m_hasChapters m_chaptersLoaded |
| 73 | `src/activities/settings/OpdsSettingsActivity.h` | `OpdsSettingsActivity` | isNewServer showSaveError showSyncConfirmed showInvalidFolder |
| 76 | `src/features/koreader_sync/Registration.cpp` | `ns:<anon-ns>` | pushTaskRunning pushDeferDeadlineMs pushAttempted lastPushAttemptMs |
| 79 | `src/network/background/BackgroundWifiCoordinator.h` | `BackgroundWifiCoordinator` | wifiAutoConnectAttempted_ sessionRequested_ sessionStarted_ lastAutoConnectLoggedAction_ |
| 80 | `src/network/server/RemoteKeyboardSession.h` | `RemoteKeyboardSession` | nextId password lastClaimAt completed |
| 81 | `lib/EpdFont/SdCardFont.h` | `SdCardFont` | styleCount_ overflowCount_ loaded_ |
| 83 | `lib/Epub/Epub/Section.h` | `Section` | fileOpenForReading pageCount createSectionFile |
| 93 | `lib/hal/HalClock.h` | `HalClock` | _available _hasCachedTime _lastPollMs |
| 95 | `lib/hal/HalGPIO.h` | `HalGPIO` | lastUsbConnected usbStateChanged virtualButtons |
| 101 | `src/activities/ActivityWithSubactivity.h` | `ActivityWithSubactivity` | isLoopingSubActivity pendingExit pendingSubActivity |
| 111 | `src/components/OptionPopup.h` | `OptionPopup` | active inputReady ignoreConfirmRelease |
| 113 | `src/main.cpp` | `ns:<anon-ns>` | safeModeActive activityManagerReady displayAndFontsReady |
| 116 | `src/network/http/HttpDownloader.cpp` | `DownloadContext` | cancelFlag writeOk aborted |
| 117 | `src/network/ota/OtaUpdater.h` | `OtaUpdater` | updateAvailable render factoryResetOnInstall |
| 120 | `src/network/server/RemoteKeyboardNetworkSession.h` | `State` | ready apMode usingExistingServer |
| 125 | `src/util/LuaManager.h` | `LuaManager` | begin initialized wantsExit |
| 133 | `lib/Html/HtmlSection.h` | `HtmlSection` | pageCount fileOpenForReading |
| 135 | `lib/InflateReader/InflateReader.h` | `InflateReader` | init usesSharedWindow |
| 140 | `lib/Markdown/MarkdownSection.h` | `MarkdownSection` | pageCount fileOpenForReading |
| 144 | `lib/ZipFile/ZipFile.h` | `ZipFile` | lastCentralDirPos lastCentralDirPosValid |
| 154 | `open-x4-sdk/libs/display/EInkDisplay/include/EInkDisplay.h` | `X3GrayState` | lastBaseWasPartial lsbValid |
| 155 | `open-x4-sdk/libs/hardware/InputManager/include/InputManager.h` | `InputManager` | lastState lastDebounceTime |
| 156 | `src/BookmarkStore.h` | `BookmarkStore` | getAllBookmarkedBooks dirty |
| 159 | `src/OpdsServerStore.h` | `OpdsServerStore` | loadedThisBoot_ dirty_ |
| 161 | `src/activities/home/HomeCarouselCache.h` | `HomeCarouselCache` | frameCount lastCenterIdx |
| 165 | `src/activities/reader/DictionaryActivity.h` | `DictionaryActivity` | showingDefinition dictMissing |
| 172 | `src/activities/todo/DayDetailActivity.h` | `DayDetailActivity` | skipInitialInput priorityAdjustLatched |
| 174 | `src/activities/util/LuaActivity.h` | `LuaActivity` | scriptLoaded inputReady |
| 180 | `src/features/claude_bridge/Registration.cpp` | `ns:<anon-ns>` | slotMutex activityAttached |
| 182 | `src/features/terminus_sleep/Registration.cpp` | `VerifiedFileSink` | opened writeFailed |
| 183 | `src/main.cpp` | `ns:<file>` | deepSleepInProgress lastActivityTime |
| 186 | `src/network/http/HttpDownloader.cpp` | `FetchContext` | writeOk aborted |
| 191 | `src/network/ota/SerialOtaSession.h` | `SerialOtaSession` | inProgress_ lastActivityMs_ |
| 195 | `src/network/server/RemoteKeyboardNetworkSession.h` | `RemoteKeyboardNetworkSession` | state startedAp |
| 200 | `src/network/wifi/WifiScanCache.h` | `WifiScanCache` | storedAtMs hasResult |
| 202 | `src/util/AnnotationStore.h` | `AnnotationStore` | dirty loaded |
| 216 | `lib/hal/HalSystem.cpp` | `ns:HalSystem` | pendingPanicReport |

### HY — Hybrid: explicit enum + hidden flags (29)

| # | File | Owner | Control fields |
|---|---|---|---|
| 7 | `src/activities/util/KeyboardEntryActivity.h` | `KeyboardEntryActivity` | passwordVisible inputMode lastRemoteRefreshAt symMode confirmHeld confirmLongHandled cursorMode togglePos upHeld upLongHandled downHeld downLongHandled rightHel |
| 12 | `src/network/background/BackgroundWebServer.h` | `BackgroundWebServer` | state stateStartMs nextRetryMs retryAttempts sessionStartMs lastStartupDeferLogMs sessionBlocked allowRunCached usbConnectedCached lastAllowRunState allowRunSta |
| 14 | `src/activities/network/CrossPointWebServerActivity.h` | `CrossPointWebServerActivity` | state joinCurrentNetwork lingerLastActivityMs networkMode isApMode lastProgressReceived lastProgressTotal lastCompleteAt lastHandleClientTime firstDisconnectAt  |
| 15 | `src/network/background/BackgroundWifiService.h` | `BackgroundWifiService` | taskHandle stopRequested keepWifiOnStop connected serving wifiOwned requestCount nextStartAllowedMs shelfRefreshAttempted serviceState stop |
| 17 | `src/activities/network/WifiSelectionActivity.h` | `WifiSelectionActivity` | state radioStep radioStepReadyAt selectedRequiresPassword usedSavedPassword refreshingInBackground backgroundReleaseFailed connectionStartTime connectFailureGra |
| 21 | `src/activities/browser/OpdsBookBrowserActivity.h` | `OpdsBookBrowserActivity` | state consumeConfirm consumeBack catalogTruncated pendingAction pendingEntry pendingQuery showingCachedCatalog confirmPressStartMs |
| 29 | `src/activities/home/FileBrowserActivity.h` | `FileBrowserActivity` | lockNextConfirmRelease mode lockLongPressBack longPressBackHandled longPressConfirmHandled pendingCompletedFeedback completedFeedbackIsFinished completedFeedbac |
| 30 | `src/activities/ActivityManager.h` | `ActivityManager` | pendingActivity pendingAction pendingReaderPath renderTaskHandle waitingTaskHandle renderingMutex requestedUpdate |
| 31 | `src/activities/network/CalibreConnectActivity.h` | `CalibreConnectActivity` | state lastHandleClientTime lastProgressReceived lastProgressTotal lastCompleteAt lastProcessedCompleteAt exitRequested |
| 33 | `src/activities/settings/OtaUpdateActivity.h` | `OtaUpdateActivity` | state lastUpdaterPercentage usingFeatureStore restartAtMs otaWorkerTaskHandle workerExitRequested workerHasExited |
| 38 | `src/simulator/SimulatorSmokeTest.cpp` | `SimulatorSmokeTest` | step inputScript scriptStep scriptDoneStep lastFrameHash claudeDeadline claudeDeliverySettleDeadline |
| 40 | `lib/JsonParser/StreamingJsonParser.h` | `StreamingJsonParser` | state expectingValue escaped tokenOverflow error nestingDepth |
| 45 | `src/activities/reader/KOReaderSyncActivity.h` | `KOReaderSyncActivity` | state hasRemoteProgress syncTaskHandle syncTaskExited wifiActivated lockInitialConfirmRelease |
| 47 | `src/activities/settings/ScreenCleanActivity.h` | `ScreenCleanActivity` | cleaning completed darkModeSaved savedDarkMode mode lastStageRenderedAt |
| 63 | `lib/GfxRenderer/FontCacheManager.h` | `FontCacheManager` | scanMode_ scanCodepointCount_ scanFontCount_ scanOverflowWarned_ |
| 64 | `lib/GfxRenderer/GfxRenderer.h` | `GfxRenderer` | renderMode fadingFix darkMode _stripActive |
| 72 | `src/activities/settings/FontDownloadActivity.h` | `FontDownloadActivity` | state_ cancelRequested_ hasRetryFamily_ needsManifestReload_ |
| 74 | `src/activities/settings/ValidateSleepImagesActivity.h` | `ValidateSleepImagesActivity` | state scanStarted validCount invalidCount |
| 77 | `src/features/terminus_sleep/TrmnlViewActivity.h` | `TrmnlViewActivity` | status refreshPending repackPending chargingRetryAtMs |
| 102 | `src/activities/AnkiActivity.h` | `AnkiActivity` | mode showingBack csvShowingBack |
| 108 | `src/activities/settings/KOReaderAuthActivity.h` | `KOReaderAuthActivity` | state authTaskHandle authTaskExited |
| 109 | `src/activities/settings/SdFirmwareUpdateActivity.h` | `SdFirmwareUpdateActivity` | state recoveryMode lastRenderedPercent |
| 128 | `lib/Epub/Epub/converters/ImageDimsProbe.h` | `ImageDimsProbe` | state sofPending |
| 160 | `src/activities/boot_sleep/SleepActivity.h` | `SleepActivity` | selectedPinnedImageRendered_ selectedPinnedImageRenderStage_ |
| 168 | `src/activities/settings/ClockSyncActivity.h` | `ClockSyncActivity` | state shouldTearDownWifiOnExit |
| 169 | `src/activities/settings/FactoryResetActivity.h` | `FactoryResetActivity` | state restartAtMs |
| 179 | `src/features/claude_bridge/Registration.cpp` | `Slot` | state createdAtMs |
| 188 | `src/network/ota/OtaWebCheck.cpp` | `OtaWebCheckData` | state available |
| 206 | `src/util/LuaManager.cpp` | `ns:<anon-ns>` | s_wifiState s_ownedWifi |

### PA — Streaming parser/decoder context (implicit, per-parse) (15)

| # | File | Owner | Control fields |
|---|---|---|---|
| 2 | `lib/Epub/Epub/parsers/ChapterHtmlSlimParser.h` | `ChapterHtmlSlimParser` | skipUntilDepth boldUntilDepth italicUntilDepth underlineUntilDepth strikethroughUntilDepth nextWordContinues htmlEnded emptyTextBlockAfterImage extraParagraphSp |
| 8 | `lib/KOReaderSync/ProgressMapper.cpp` | `ParagraphStreamer` | globalInTag globalInEntity revPFound revDone pCount liCount paragraphHtmlDepth stepCount insideStep htmlDepth stepEnteredAtDepth tagIsClose matchedDepth capturi |
| 13 | `lib/Markdown/MarkdownRenderer.h` | `MarkdownRenderer` | extraParagraphSpacing hyphenationEnabled focusReadingEnabled guideReadingEnabled pageCount currentDepth depthLimitExceeded isBold isItalic isPreformatted listDe |
| 25 | `lib/KOReaderSync/ChapterXPathResolver.cpp` | `XPathProgressResolver` | lastEligibleEnd parseOk insideBody stopped pendingTextNode bodyDepth nonVisibleDepth parentStates |
| 26 | `lib/OpdsParser/OpdsParser.h` | `OpdsParser` | inEntry inTitle inAuthor inAuthorName inId collectCurrentEntry errorOccured feedTruncated |
| 39 | `lib/JpegToBmpConverter/JpegToBmpConverter.cpp` | `BmpConvertCtx` | oneBit needsScaling smoothUpscale nextOutY_srcStart rowCount error |
| 41 | `lib/KOReaderSync/ChapterXPathResolver.cpp` | `ParagraphTextCounter` | parseOk insideBody stopped bodyDepth nonVisibleDepth lastTextEndChars |
| 42 | `lib/KOReaderSync/ChapterXPathResolver.cpp` | `XPathParagraphResolver` | parseOk insideBody stopped bodyDepth paragraphCount parentStates |
| 61 | `lib/Epub/Epub/converters/GifRaster.cpp` | `Decoder` | paletteCount bitCount interlaced hasTrans |
| 84 | `lib/Epub/Epub/converters/GifToFramebufferConverter.cpp` | `GifRender` | caching lastDstY interlaced |
| 90 | `lib/JsonParser/ReleaseJsonParser.h` | `ReleaseJsonParser` | assetDepth tagFound firmwareFound |
| 129 | `lib/Epub/Epub/converters/PngToFramebufferConverter.cpp` | `PngContext` | lastDstY caching |
| 139 | `lib/Markdown/MarkdownParser.h` | `MarkdownParser` | nodeCount limitExceeded |
| 193 | `src/network/server/CrossPointWebServer.h` | `FontUploadState` | valid magicChecked |
| 197 | `src/network/server/WebDAVHandler.h` | `WebDAVHandler` | _putOk _putExisted |

### EX — Explicit enum machine (no hidden extra state) (9)

| # | File | Owner | Control fields |
|---|---|---|---|
| 86 | `lib/Epub/Epub/parsers/ContentOpfParser.h` | `ContentOpfParser` | state elementDepth useItemIndex |
| 87 | `lib/Epub/Epub/parsers/TocNavParser.h` | `TocNavParser` | state elementDepth olDepth |
| 88 | `lib/Epub/Epub/parsers/TocNcxParser.h` | `TocNcxParser` | state elementDepth currentDepth |
| 103 | `src/activities/home/MyLibraryActivity.h` | `MyLibraryActivity` | pendingSubActivityExit viewMode embedded |
| 107 | `src/activities/settings/ClearCacheActivity.h` | `ClearCacheActivity` | state clearedCount failedCount |
| 131 | `lib/Epub/Epub/parsers/ContainerParser.h` | `ContainerParser` | state elementDepth |
| 223 | `src/activities/home/PokemonAssignActivity.h` | `PokemonAssignActivity` | phase_ |
| 226 | `src/activities/settings/ResetSettingsActivity.h` | `ResetSettingsActivity` | state |
| 230 | `src/main.cpp` | `SerialOtaFlashCtx` | state |

### DD — Dead duplicate state (1)

| # | File | Owner | Control fields |
|---|---|---|---|
| 118 | `src/network/server/CrossPointWebServer.cpp` | `ns:<anon-ns>` | wsUploadStartTime wsUploadInProgress wsLastCompleteAt |

### VE — Vendored third-party library (18)

| # | File | Owner | Control fields |
|---|---|---|---|
| 10 | `lib/third_party/cpp-httplib/httplib.h` | `ClientImpl` | socket_should_be_closed_when_request_is_done_ keep_alive_ follow_location_ path_encode_ tcp_nodelay_ ipv6_v6only_ compress_ decompress_ has_payload_max_length_  |
| 27 | `lib/third_party/cpp-httplib/httplib.h` | `ns:tls` | set_min_version load_system_certs pending is_peer_closed get_cert_sans get_cert_der set_ca_store set_verify_callback |
| 44 | `lib/third_party/cpp-httplib/httplib.h` | `WebSocketClient` | create_stream is_valid_ tcp_nodelay_ ipv6_v6only_ is_ssl_ server_certificate_verification_ |
| 68 | `lib/third_party/cpp-httplib/httplib.h` | `Server` | is_running_ is_decommissioned tcp_nodelay_ ipv6_v6only_ |
| 96 | `lib/third_party/cpp-httplib/httplib.h` | `BodyReader` | has_content_length chunked eof |
| 97 | `lib/third_party/cpp-httplib/httplib.h` | `ChunkedDecoder` | finished last_chunk_total last_chunk_offset |
| 98 | `lib/third_party/cpp-httplib/httplib.h` | `MbedTlsContext` | is_server verify_client has_verify_callback |
| 99 | `lib/third_party/cpp-httplib/httplib.h` | `WolfSSLContext` | is_server verify_client has_verify_callback |
| 148 | `lib/third_party/cpp-httplib/httplib.h` | `CFHostContext` | completed success |
| 149 | `lib/third_party/cpp-httplib/httplib.h` | `Request` | body_consumed_ is_chunked_content_provider_ |
| 150 | `lib/third_party/cpp-httplib/httplib.h` | `Response` | is_chunked_content_provider_ content_provider_success_ |
| 151 | `lib/third_party/cpp-httplib/httplib.h` | `SSEClient` | running_ connected_ |
| 152 | `lib/third_party/cpp-httplib/httplib.h` | `WebSocket` | is_server_ closed_ |
| 153 | `lib/third_party/md4c/md4c.c` | `MD_CTX_tag` | last_line_has_list_loosening_effect last_list_item_starts_with_two_blank_lines |
| 212 | `lib/Lua/lstate.c` | `LG` | g |
| 213 | `lib/Lua/lstate.c` | `LX` | l |
| 214 | `lib/Lua/lstrlib.c` | `GMatchState` | ms |
| 217 | `lib/third_party/expat/xmlparse.c` | `XML_ParserStruct` | m_parsingStatus |

### DA — Value / config / DTO / policy input (no transitions) (78)

| # | File | Owner | Control fields |
|---|---|---|---|
| 3 | `src/components/themes/BaseTheme.h` | `ThemeMetrics` | homeRecentBooksCount homeContinueReadingInMenu homeNavigationMode homeUsesCarouselCache homeUsesDualSizeCoverThumbs homeStartInMenuWhenEmpty keyboardBottomAlign |
| 9 | `lib/Epub/Epub/ParsedText.h` | `ParsedText` | heapTruncated wordContinues wordNoSpaceBefore wordIsFocusSuffix extraParagraphSpacing forceParagraphIndents hyphenationEnabled focusReadingEnabled guideReadingE |
| 19 | `lib/Epub/Epub/blocks/BlockStyle.h` | `BlockStyle` | textIndentDefined textAlignDefined isRtl directionDefined fromBrElement fontScaleDefined pageBreakBefore pageBreakAfter keepWithNext |
| 23 | `lib/EpdFont/SdCardFont.h` | `CpFontHeader` | intervalCount glyphCount is2Bit kernLeftEntryCount kernRightEntryCount kernLeftClassCount kernRightClassCount ligaturePairCount |
| 24 | `lib/Epub/Epub/parsers/InlineStyleEntry.h` | `StyleStackEntry` | hasBold hasItalic hasUnderline hasStrikethrough hasDirection setsParagraphDirection hasSup hasSub |
| 34 | `src/features/terminus_sleep/RefreshEvidence.h` | `RefreshCycleOutcome` | wifiStarted wifiConnected fetchAttempted fetchOk usedStaleImage renderCompleted rearmArmed |
| 36 | `src/network/background/BackgroundServerPolicy.h` | `ReconcileInput` | sessionWanted blockedByActivity usbBackgroundServerRunning staConnected bgWifiRunning bgWifiPendingOrRunning wifiAutoConnectAttempted |
| 37 | `src/network/http/FetchFailure.h` | `ClassifyInput` | https admitted clientAllocated writeOk aborted overflowed bodyComplete |
| 48 | `src/network/wifi/WifiEntryPolicy.h` | `EntryInput` | linkUp backgroundServiceRunning allowAutoConnect hasLastCredential scanCacheFresh backgroundReleaseFailed |
| 51 | `lib/KOReaderSync/CrossPointPosition.h` | `CrossPointPosition` | hasVisibleTextOffset hasParagraphIndex hasLiIndex hasResolvedSpineIndex hasMappedPage |
| 55 | `src/activities/reader/SelectionCapturePolicy.h` | `ActionBuildOptions` | dictionary anki annotations highlight removeHighlight |
| 58 | `src/network/background/BackgroundServerPolicy.h` | `OnChargeServerInput` | hasBackgroundServerCapability smartEnabled usbConnected blockedByActivity bgWifiRunning |
| 62 | `lib/Epub/Epub/converters/ImageToFramebufferDecoder.h` | `RenderConfig` | useGrayscale useDithering performanceMode useExactDimensions |
| 69 | `src/SettingInfo.h` | `SettingInfo` | action obfuscated configuratorExport configuratorHidden |
| 70 | `src/activities/home/HomeBackgroundServerPolicy.h` | `HomeBackgroundServerBlockInput` | recentsLoading firstRenderDone carouselWarmupPending coverDecodePending |
| 71 | `src/activities/reader/ReadingStatsStore.h` | `ReadingBookStats` | totalReadingMs lastSessionMs lastProgressPercent completed |
| 75 | `src/activities/todo/TodoItem.h` | `TodoItem` | checked isHeader isAgenda isSection |
| 85 | `lib/Epub/Epub/parsers/ChapterHtmlSlimParser.h` | `BufferedTableRow` | hasHeaderCell hasDataCell effectiveColumnCount |
| 89 | `lib/GfxRenderer/Bitmap.h` | `Bitmap` | dithering topDown nativePalette |
| 91 | `lib/Markdown/MarkdownAST.h` | `MdTableDetail` | columnCount headRowCount bodyRowCount |
| 92 | `lib/ZipFile/ZipFile.h` | `ZipInspect` | kind hasDeflate entryCount |
| 94 | `lib/hal/HalGPIO.cpp` | `X3ProbeResult` | bq27220 ds3231 qmi8658 |
| 104 | `src/activities/reader/ReaderUtils.h` | `PageTurnResult` | prev next fromSideBtn |
| 105 | `src/activities/reader/ReadingStatsAnalytics.h` | `GoalProgress` | readingMs goalMs met |
| 106 | `src/activities/reader/ReadingStatsStore.h` | `ReadingSessionSnapshot` | valid sessionMs counted |
| 110 | `src/activities/util/IntervalSelectionActivity.h` | `IntervalSelectionActivity` | readerActivity allowPowerAsConfirm ignoreConfirmRelease |
| 112 | `src/core/features/FeatureCatalog.h` | `FeatureDescriptor` | enabled requiresAllCount requiresAnyCount |
| 114 | `src/network/background/BackgroundServerPolicy.h` | `AutoConnectInput` | connectWanted waitingForNewCredential hasCredentialForLastSsid |
| 115 | `src/network/background/BackgroundWifiCoordinator.h` | `BackgroundWifiReconcileContext` | blockedByActivity usbBackgroundServerRunning usbPowered |
| 119 | `src/network/server/CrossPointWebServer.h` | `WsUploadStatus` | inProgress lastCompleteSize lastCompleteAt |
| 121 | `src/network/server/RemoteKeyboardSession.h` | `Snapshot` | active isPassword lastClaimAt |
| 122 | `src/network/wifi/WifiEntryPolicy.h` | `ScanRetryInput` | failureCount maxRetries baseDelayMs |
| 124 | `src/util/FlashcardsStore.h` | `FlashcardSessionSummary` | correctCount failedCount newSeenCount |
| 130 | `lib/Epub/Epub/css/CssStyle.h` | `CssStyle` | pageBreakBefore pageBreakAfter |
| 132 | `lib/Epub/Epub/parsers/InlineStyleEntry.h` | `ParagraphDirection` | defined isRtl |
| 136 | `lib/KOReaderSync/KOReaderSyncClient.h` | `KOReaderProgress` | metadata position |
| 137 | `lib/Markdown/MarkdownAST.h` | `MdListItemDetail` | isTask taskChecked |
| 138 | `lib/Markdown/MarkdownNavigation.h` | `LinkEntry` | isInternal isImage |
| 142 | `lib/PngToBmpConverter/PngToBmpConverter.cpp` | `PngDecodeContext` | bitDepth idatFinished |
| 157 | `src/CrossPointSettings.h` | `CrossPointSettings` | statusBarChapterPageCount lastTimeSyncEpoch |
| 162 | `src/activities/home/RecentBooksActivity.h` | `RecentBooksActivity` | partyMode longPressFired |
| 163 | `src/activities/reader/BookReadingStats.h` | `BookReadingStats` | sessionCount isCompleted |
| 164 | `src/activities/reader/ControlsOptionsActivity.h` | `ControlsOptionsActivity` | settingsCount readerSettingsChanged_ |
| 166 | `src/activities/reader/ReaderInputPolicy.h` | `PhysicalConfirmRelease` | active durationMs |
| 167 | `src/activities/reader/ReaderOptionsActivity.h` | `ReaderOptionsActivity` | settingsCount readerSettingsChanged_ |
| 170 | `src/activities/settings/FontDownloadActivity.h` | `ManifestFamily` | installed hasUpdate |
| 171 | `src/activities/settings/OpdsServerListActivity.h` | `OpdsServerListActivity` | pickerMode embedded |
| 173 | `src/activities/todo/DayIndexActivity.h` | `DayIndexEntry` | openCount doneCount |
| 176 | `src/core/CoreBootstrap.h` | `FeatureSystemStatus` | initialized dependencyGraphValid |
| 178 | `src/core/features/FeatureModules.h` | `HomeCardDataResult` | handled loaded |
| 181 | `src/features/status_overlay/ReaderContext.h` | `ReaderContext` | active pageBookmarked |
| 184 | `src/network/background/BackgroundServerPolicy.h` | `ReconcileDecision` | action stopKeepWifi |
| 185 | `src/network/background/RecoverHeapAfterWifiPolicy.h` | `Input` | wifiOff sessionKeepsWifi |
| 187 | `src/network/ota/OtaUpdater.cpp` | `ChannelResolution` | candidateCount factoryResetOnInstall |
| 189 | `src/network/ota/OtaWebCheck.h` | `OtaWebCheckSnapshot` | status available |
| 190 | `src/network/ota/SerialOtaSession.h` | `SerialOtaHandleResult` | handled restartRequested |
| 192 | `src/network/server/CrossPointWebServer.h` | `FileInfo` | isEpub isDirectory |
| 194 | `src/network/server/FileListApi.h` | `DirEntry` | isEpub isDirectory |
| 196 | `src/network/server/SettingsApply.h` | `SettingsApplyTally` | appliedCount updatedKoreaderSettings |
| 198 | `src/network/wifi/WifiEntryPolicy.h` | `ScanRetryDecision` | retry delayMs |
| 199 | `src/network/wifi/WifiScanCache.h` | `WifiNetworkInfo` | isEncrypted hasSavedPassword |
| 203 | `src/util/BookProgressDataStore.h` | `ProgressData` | kind pageCount |
| 204 | `src/util/FlashcardsStore.h` | `FlashcardCardProgress` | correctCount failed |
| 205 | `src/util/HarnessCommand.h` | `ButtonCommand` | status heldDurationMs |
| 207 | `src/util/PokemonPartySprites.h` | `RefreshDecision` | forceFullRefresh requestRedraw |
| 208 | `src/util/PokemonPartySprites.h` | `SyncResult` | missingCount newlyCachedCount |
| 209 | `src/util/PokemonProgress.h` | `PokemonAssignment` | valid chain |
| 210 | `src/util/WifiCredentialStore.h` | `WifiCredentialSummary` | hasPassword isLastConnected |
| 211 | `lib/Epub/Epub/converters/DirectPixelWriter.h` | `DirectPixelWriter` | mode |
| 215 | `lib/Markdown/MarkdownPreprocessor.h` | `PreprocessResult` | status |
| 220 | `src/activities/ActivityResult.h` | `NetworkModeResult` | mode |
| 222 | `src/activities/home/FileBrowserActionActivity.h` | `MenuItem` | action |
| 224 | `src/activities/reader/EpubReaderMenuActivity.h` | `EpubReaderMenuActivity` | pendingOrientation |
| 225 | `src/activities/reader/EpubReaderMenuActivity.h` | `MenuItem` | action |
| 227 | `src/activities/util/FullScreenMessageActivity.h` | `FullScreenMessageActivity` | refreshMode |
| 228 | `src/core/registries/ReaderRegistry.h` | `ReaderOpenResult` | status |
| 229 | `src/core/registries/SettingsActionRegistry.h` | `SettingsActionEntry` | action |
| 231 | `src/network/background/BackgroundServerPolicy.h` | `AutoConnectDecision` | action |

### ST — Statistics counters only (5)

| # | File | Owner | Control fields |
|---|---|---|---|
| 82 | `lib/EpdFont/SdCardFont.h` | `Stats` | prewarmTotalMs sdReadTimeMs seekCount |
| 123 | `src/simulator/sim_heap.cpp` | `ns:<file>` | g_sim_reader_options_full_screen g_sim_reader_preview_dropped budget_initialized |
| 126 | `lib/EpdFont/FontDecompressor.h` | `Stats` | decompressTimeMs getBitmapTimeUs |
| 141 | `lib/Memory/HeapTrace.cpp` | `ns:<anon-ns>` | markCount droppedCount |
| 201 | `src/simulator/SimulatorSmokeTest.cpp` | `ns:<file>` | g_sim_reader_options_full_screen g_sim_reader_preview_dropped |

### LK — Lock / RAII guard / init-only (10)

| # | File | Owner | Control fields |
|---|---|---|---|
| 143 | `lib/ZipFile/ZipFile.cpp` | `ScopedOpenClose` | needsClose ok |
| 145 | `lib/hal/HalPowerManager.h` | `Lock` | valid held |
| 146 | `lib/hal/HalStorage.cpp` | `HalStorage` | mutex_ held_ |
| 147 | `lib/hal/HalStorage.h` | `HalStorage` | initialized storageMutex |
| 158 | `src/CrossPointState.cpp` | `PendingStateLock` | mutex_ held_ |
| 175 | `src/core/CoreBootstrap.cpp` | `ns:<anon-ns>` | gFeatureStatus gFeatureRegistrationsInitialized |
| 218 | `src/CrossPointState.cpp` | `pendingStateMutex` | mutex |
| 219 | `src/SpiBusMutex.cpp` | `SpiBusMutex::get` | spiMutex |
| 221 | `src/activities/boot_sleep/SleepActivity.cpp` | `get` | mutex |
| 232 | `src/util/AnkiStore.h` | `AnkiStore` | mutex_ |

### AR — Scanner artifact (functions, not state) (8)

| # | File | Owner | Control fields |
|---|---|---|---|
| 20 | `lib/FsHelpers/FsHelpers.h` | `ns:FsHelpers` | hasJpgExtension hasPngExtension hasBmpExtension hasGifExtension hasEpubExtension hasXtcExtension hasTxtExtension hasMarkdownExtension hasCssExtension |
| 65 | `lib/JpegToBmpConverter/JpegToBmpConverter.h` | `JpegToBmpConverter` | jpegFileToBmpStreamInternal jpegFileToBmpStream jpegFileToBmpStreamWithSize jpegFileTo1BitBmpStreamWithSize |
| 66 | `lib/PngToBmpConverter/PngToBmpConverter.h` | `PngToBmpConverter` | pngFileToBmpStreamInternal pngFileToBmpStream pngFileToBmpStreamWithSize pngFileTo1BitBmpStreamWithSize |
| 78 | `src/network/background/BackgroundServerPolicy.h` | `ns:background_server` | canStart requestStop noteStopTimeout noteCleanupComplete |
| 100 | `src/JsonSettingsIO.h` | `ns:JsonSettingsIO` | loadSettings loadWifi loadOpds |
| 127 | `lib/Epub/Epub.h` | `Epub` | parseContentOpf load |
| 134 | `lib/ImageConverter/ImageConverter.h` | `ImageConverter` | convertToBmpStream convertTo1BitBmpStream |
| 177 | `src/core/features/FeatureModules.h` | `FeatureModules` | hasCapability supportsSettingAction |

## Single-control-field owners: 140

- value: 73
- error-latch: 18
- 2-state latch: 17
- edge/throttle timer: 14
- lease: 10
- lazy-init: 8

| File:line | Owner | Field | Class |
|---|---|---|---|
| `lib/EpdFont/FontDecompressor.h:68` | `FontDecompressor` | `pageSlotCount` | value |
| `lib/EpdFont/FontDecompressor.h:65` | `PageSlot` | `glyphCount` | value |
| `lib/EpdFont/SdCardFont.cpp:81` | `LowestCodepoints` | `largestAt_` | value |
| `lib/EpdFont/SdCardFont.cpp:100` | `SharedIntervals` | `bmp16` | value |
| `lib/EpdFont/SdCardFont.h:146` | `BmpInterval16` | `last` | edge/throttle timer |
| `lib/Epub/Epub/Page.cpp:12` | `ns:<anon-ns>` | `g_outOfMemoryFlag` | error-latch |
| `lib/Epub/Epub/Page.h:101` | `PageTableFragment` | `columnCount` | value |
| `lib/Epub/Epub/Page.h:78` | `TableFragmentCell` | `isHeader` | value |
| `lib/Epub/Epub/Page.h:88` | `TableFragmentRow` | `headerSeparator` | value |
| `lib/Epub/Epub/ParsedText.cpp:30` | `ns:<anon-ns>` | `heapTruncationTallyCount` | error-latch |
| `lib/Epub/Epub/blocks/ImageBlock.cpp:30` | `ns:<anon-ns>` | `failedImageCount` | error-latch |
| `lib/Epub/Epub/converters/GifRaster.h:47` | `DecodeInfo` | `interlaced` | value |
| `lib/Epub/Epub/converters/JpegToFramebufferConverter.cpp:48` | `JpegContext` | `caching` | value |
| `lib/Epub/Epub/converters/PixelCache.h:42` | `PixelCache` | `ok` | error-latch |
| `lib/Epub/Epub/css/CssParser.cpp:21` | `StackBuffer` | `overflowed` | error-latch |
| `lib/Epub/Epub/css/CssParser.h:158` | `CssParser` | `ruleGrowthStopped_` | error-latch |
| `lib/Epub/Epub/hyphenation/Hyphenator.h:13` | `BreakInfo` | `requiresInsertedHyphen` | value |
| `lib/Epub/Epub/hyphenation/LiangHyphenation.cpp:84` | `AugmentedWord` | `charCount_` | value |
| `lib/Epub/Epub/hyphenation/LiangHyphenation.cpp:193` | `AutomatonState` | `childCount` | value |
| `lib/Epub/Epub/parsers/ChapterHtmlSlimParser.cpp:483` | `PreparedSegment` | `columnCount` | value |
| `lib/Epub/Epub/parsers/ChapterHtmlSlimParser.h:103` | `BufferedTable` | `unsupported` | error-latch |
| `lib/Epub/Epub/parsers/ChapterHtmlSlimParser.h:87` | `BufferedTableCell` | `isHeader` | value |
| `lib/GfxRenderer/BitmapHelpers.h:298` | `FloydSteinbergDitherer` | `rowCount` | value |
| `lib/GfxRenderer/FontCacheManager.h:39` | `PrewarmScope` | `active_` | lease |
| `lib/GfxRenderer/GfxRenderer.cpp:384` | `GfxRenderer::drawPixel` | `oobWarned` | error-latch |
| `lib/GfxRenderer/GfxRenderer.h:304` | `FrameBufferLoan` | `active_` | lease |
| `lib/HttpHeader/HttpHeader.h:11` | `ns:<file>` | `isValidHttpHeader` | value |
| `lib/HttpOrigin/HttpOrigin.h:9` | `Origin` | `https` | value |
| `lib/I18n/I18n.h:30` | `I18n` | `isLanguageAvailable` | value |
| `lib/InflateReader/InflateReader.cpp:21` | `ns:<anon-ns>` | `g_sharedWindowInUse` | lease |
| `lib/KOReaderSync/KOReaderPendingProgress.h:87` | `ns:kosync_pending` | `queue` | 2-state latch |
| `lib/KOReaderSync/KOReaderSyncClient.cpp:45` | `ResponseBuffer` | `overflowed` | error-latch |
| `lib/KOReaderSync/KOReaderSyncClient.h:26` | `KOReaderMetadata` | `seriesIndex` | value |
| `lib/KOReaderSync/KOReaderSyncClient.h:41` | `KOReaderRichPosition` | `paragraphIndex` | value |
| `lib/KOReaderSync/KOReaderSyncClient.h:122` | `KOReaderSyncClient` | `lastHttpCode` | edge/throttle timer |
| `lib/Logging/Logging.cpp:33` | `ns:<anon-ns>` | `developerModeLoggingEnabled` | value |
| `lib/Markdown/Markdown.cpp:82` | `HtmlOutput` | `ok` | error-latch |
| `lib/Markdown/Markdown.cpp:32` | `SourceVersion` | `modifyTime` | edge/throttle timer |
| `lib/Markdown/Markdown.h:43` | `EmbedBudget` | `rejected` | error-latch |
| `lib/Markdown/Markdown.h:50` | `Markdown` | `loaded` | lazy-init |
| `lib/Markdown/MarkdownAST.h:105` | `MdLinkDetail` | `isAutolink` | value |
| `lib/Markdown/MarkdownAST.h:81` | `MdListDetail` | `tight` | value |
| `lib/Markdown/MarkdownAST.h:99` | `MdTableCellDetail` | `isHeader` | value |
| `lib/Markdown/MarkdownNavigation.h:70` | `MarkdownNavigation` | `depthLimitExceeded` | error-latch |
| `lib/Markdown/MarkdownOptional.h:21` | `MdOptional` | `hasValue` | value |
| `lib/Memory/BuildScratch.cpp:13` | `ns:<anon-ns>` | `claimed` | lease |
| `lib/Memory/HeapGuard.h:73` | `ns:heapguard` | `canAllocate` | value |
| `lib/MiniBidi/minibidi.h:109` | `ns:<file>` | `is_rtl_class` | value |
| `lib/OpdsParser/OpenSearchParser.cpp:15` | `OpenSearchState` | `foundAtom` | value |
| `lib/Serialization/Serialization.h:147` | `BufferedWriter` | `failed_` | error-latch |
| `lib/Txt/Txt.h:12` | `Txt` | `loaded` | lazy-init |
| `lib/Xtc/Xtc.h:29` | `Xtc` | `loaded` | lazy-init |
| `lib/Xtc/Xtc/XtcTypes.h:101` | `PageInfo` | `bitDepth` | value |
| `lib/Xtc/Xtc/XtcTypes.h:40` | `XtcHeader` | `pageCount` | value |
| `lib/ZipFile/StoredZipWriter.cpp:28` | `CdFields` | `modTime` | edge/throttle timer |
| `lib/ZipFile/ZipFile.h:41` | `ZipDetails` | `isSet` | value |
| `lib/hal/HalStorage.h:88` | `HalFile` | `seekCur` | value |
| `lib/hal/VirtualButtonState.h:78` | `VirtualButtonState` | `heldTime` | edge/throttle timer |
| `open-x4-sdk/libs/hardware/SDCardManager/include/SDCardManager.h:49` | `SDCardManager` | `initialized` | lazy-init |
| `src/SdCardFontSystem.h:51` | `SdCardFontSystem` | `registryDirty_` | 2-state latch |
| `src/SettingInfo.h:84` | `VisibleWhen` | `notEqual` | value |
| `src/SilentRestart.h:8` | `ns:<file>` | `silentRestart` | value |
| `src/activities/Activity.h:43` | `Activity` | `renderPending` | 2-state latch |
| `src/activities/ActivityResult.h:85` | `ActivityResult` | `isCancelled` | value |
| `src/activities/ActivityResult.h:72` | `ControlsOptionsResult` | `readerSettingsChanged` | value |
| `src/activities/ActivityResult.h:12` | `WifiResult` | `connected` | value |
| `src/activities/RenderLock.h:7` | `RenderLock` | `isLocked` | lease |
| `src/activities/ble_page_turner/BlePageTurnerActivity.h:18` | `BlePageTurnerActivity` | `isConnected` | 2-state latch |
| `src/activities/books/BooksTabActivity.h:35` | `BooksTabActivity` | `stripFocused` | 2-state latch |
| `src/activities/boot_sleep/SleepActivity.cpp:167` | `SleepImageCache` | `scanned` | lazy-init |
| `src/activities/boot_sleep/SleepActivity.cpp:226` | `SleepLandscapeScope` | `active_` | lease |
| `src/activities/boot_sleep/SleepActivity.h:25` | `CoverDrawRect` | `valid` | value |
| `src/activities/home/AlertActivity.h:7` | `AlertActivity` | `goHomeOnBack` | 2-state latch |
| `src/activities/home/BookmarksHomeActivity.h:27` | `BookmarksHomeActivity` | `longPressOpenHandled` | 2-state latch |
| `src/activities/home/FileBrowserActionActivity.h:42` | `FileBrowserActionActivity` | `ignoreConfirmRelease` | 2-state latch |
| `src/activities/home/HomeActivity.cpp:1132` | `HomeActivity::registerHeapReclaim` | `registered` | lease |
| `src/activities/home/HomeActivity.cpp:185` | `NegativeExistCache` | `occupied` | lease |
| `src/activities/home/HomeCarouselCache.h:29` | `CacheHeader` | `frameCount` | value |
| `src/activities/home/HomeExtras.h:21` | `ns:home_extras` | `isExtra` | value |
| `src/activities/home/MyLibraryActivity.cpp:102` | `NegativeExistCache` | `occupied` | lease |
| `src/activities/home/NotesActivity.h:33` | `NotesActivity` | `dirty` | 2-state latch |
| `src/activities/home/RecentBooksActivity.h:16` | `PartyBookEntry` | `hasProgress` | value |
| `src/activities/home/RecentBooksGridActivity.h:23` | `RecentBooksGridActivity` | `recentBookProgressLoaded` | lazy-init |
| `src/activities/network/CrossPointWebServerActivity.cpp:433` | `CrossPointWebServerActivity::loop` | `lastWifiCheck` | edge/throttle timer |
| `src/activities/network/CrossPointWebServerActivity.cpp:46` | `ns:<anon-ns>` | `foregroundTimeSyncRunning` | 2-state latch |
| `src/activities/reader/AnkiAddActivity.h:20` | `AnkiAddActivity` | `saved` | 2-state latch |
| `src/activities/reader/EpubReaderBookmarkListActivity.h:28` | `EpubReaderBookmarkListActivity` | `longPressConfirmHandled` | 2-state latch |
| `src/activities/reader/EpubReaderHighlightListActivity.h:27` | `EpubReaderHighlightListActivity` | `longPressConfirmHandled` | 2-state latch |
| `src/activities/reader/ReadingStatsStore.h:16` | `ReadingDayStats` | `readingMs` | edge/throttle timer |
| `src/activities/reader/SelectionModel.h:74` | `Model` | `anchored` | 2-state latch |
| `src/activities/reader/TxtReaderActivity.h:24` | `StyledLine` | `isHRule` | value |
| `src/activities/settings/FontSelectionActivity.h:30` | `FontEntry` | `isBuiltin` | value |
| `src/activities/settings/SettingsActivity.h:15` | `SettingsActivity` | `settingsCount` | value |
| `src/activities/settings/StatusBarSettingsActivity.h:28` | `StatusBarSettingsActivity` | `visibleItemCount` | value |
| `src/activities/todo/DayIndexActivity.h:32` | `DayIndexActivity` | `skipInitialInput` | 2-state latch |
| `src/components/ScreenComponents.h:15` | `TabInfo` | `selected` | value |
| `src/components/TabStrip.h:11` | `TabStripItem` | `enabled` | value |
| `src/components/themes/BaseTheme.cpp:434` | `ns:<anon-ns>` | `s_tabWidthCacheCount` | value |
| `src/components/themes/BaseTheme.h:23` | `TabInfo` | `selected` | value |
| `src/components/themes/ThemeIcons.cpp:32` | `ns:<anon-ns>` | `warned` | error-latch |
| `src/components/themes/lyra/LyraCarouselTheme.cpp:122` | `ns:<anon-ns>` | `lastCarouselSelectorIndex` | edge/throttle timer |
| `src/components/themes/minimal/MinimalTheme.cpp:111` | `selectedQuoteIndex` | `initialized` | lazy-init |
| `src/components/themes/pokemon/PokemonPartyTheme.cpp:38` | `CachedSlotData` | `valid` | value |
| `src/core/features/FeatureCatalog.h:28` | `FeatureCatalog` | `validate` | value |
| `src/core/features/FeatureModules.h:66` | `RecentBookDataResult` | `handled` | value |
| `src/core/registries/HomeActionRegistry.h:18` | `HomeActionContext` | `hasOpdsServers` | value |
| `src/core/registries/SyncServiceRegistry.h:68` | `SyncServiceRegistry` | `koreaderRegistered` | lazy-init |
| `src/core/registries/WebRouteRegistry.h:32` | `WebRouteEntry` | `routeCount` | value |
| `src/features/ble_page_turner/BlePageTurner.cpp:16` | `ns:<anon-ns>` | `deviceConnected` | 2-state latch |
| `src/features/sd_web_plugins/Registration.cpp:175` | `BoundedSink` | `overflowed_` | error-latch |
| `src/features/terminus_sleep/Registration.cpp:96` | `BoundedManifestSink` | `overflowed_` | error-latch |
| `src/features/terminus_sleep/TrmnlViewActivity.cpp:94` | `LandscapeScope` | `active_` | lease |
| `src/features/web_wifi_setup/Registration.cpp:27` | `handleWifiScan` | `scanActive` | 2-state latch |
| `src/main.cpp:273` | `refreshClockOnTick` | `lastClockRefreshMs` | edge/throttle timer |
| `src/main.cpp:260` | `refreshGlobalStatusBarOnWifiChange` | `lastStaConnected` | edge/throttle timer |
| `src/network/background/BackgroundWebServer.cpp:283` | `BackgroundWebServer::loop` | `warnedEmpty` | error-latch |
| `src/network/background/BackgroundWifiService.cpp:53` | `WifiTaskParams` | `useCurrentConnection` | value |
| `src/network/background/LibraryShelfRefreshPolicy.h:20` | `RefreshInput` | `httpServerResident` | value |
| `src/network/http/BufferedHttpUpload.h:18` | `BufferedHttpUploadConfig` | `logProgress` | value |
| `src/network/http/HttpDownloader.cpp:291` | `BoundedStringSink` | `overflowed_` | error-latch |
| `src/network/http/HttpDownloader.cpp:81` | `RedirectGuard` | `extraHeaderCount` | value |
| `src/network/ota/OtaUpdater.h:21` | `FeatureStoreEntry` | `compatible` | value |
| `src/network/server/CrossPointWebServer.cpp:452` | `CrossPointWebServer::handleClient` | `lastDebugPrint` | edge/throttle timer |
| `src/network/server/DirScan.h:11` | `DirScanEntry` | `isDirectory` | value |
| `src/network/server/FileListApi.cpp:23` | `FileListScanContext` | `showHiddenFiles` | value |
| `src/network/server/FileRoutes.cpp:16` | `RequestArg` | `present` | value |
| `src/network/server/FileRoutes.h:13` | `FileRouteOptions` | `showHiddenFiles` | value |
| `src/network/server/SettingsApi.cpp:125` | `StreamState` | `first` | value |
| `src/network/server/SettingsApi.h:11` | `SettingsApplyResult` | `appliedCount` | value |
| `src/util/AnkiStore.h:16` | `AnkiCard` | `readCount` | value |
| `src/util/BookProgressDataStore.cpp:36` | `XtcHeaderPrefix` | `pageCount` | value |
| `src/util/ButtonNavigator.h:16` | `ButtonNavigator` | `lastContinuousNavTime` | edge/throttle timer |
| `src/util/CoverThumbHeapPolicy.h:13` | `CoverThumbMemory` | `inflateWindowReserved` | value |
| `src/util/FirmwareVersion.h:53` | `Version` | `valid` | value |
| `src/util/ForkDriftNavigation.h:13` | `CoverNavResult` | `enterButtonGrid` | value |
| `src/util/ForkDriftNavigation.h:39` | `MenuNavResult` | `exitToCoverGrid` | value |
| `src/util/PokemonTeamStore.h:29` | `ns:PokemonTeamStore` | `saveTeamDocument` | value |
| `src/util/TimeSync.cpp:176` | `loop` | `lastAttemptMs` | edge/throttle timer |
| `src/util/TimeSync.cpp:221` | `noteBackgroundServerAccess` | `lastWebAccessSyncMs` | edge/throttle timer |
| `src/util/TimeSync.h:16` | `ns:TimeSync` | `syncTimeWithNtpLowMemory` | value |

# Evidence

- `transitions_candidates.txt` — for every one of the 232 candidate owners: each control field, its write count, the distinct values assigned, the writing functions, and file:line of each write site.
- `transitions_single.txt` / `single_evidence.txt` — the same for all 140 single-field owners, classified from their writes (not names): 41 never written, 33 value assignments, 29 one-way latches, 20 set+clear latches, 13 timestamps/throttles, 4 counters.
- Rule tested against every disposition: a machine owner must have ≥1 field that transitions (≥2 write sites with ≥2 values, a counter, or a by-reference countdown), or ≥2 sequenced one-way latches, or be an edge detector/debouncer re-assigned every tick. A value owner must not be a long-lived object whose control fields change across its lifetime in response to events.
- Disagreements (21) were each resolved by reading the code: #5 → IM (RefreshEvidence.cpp:199,204), #16 → IM (BookSettingsOverride.cpp:125-150), #110 and #142 → latch/value; #95/#155 kept (tick-assigned edge detector / debounce, InputManager.cpp:86-106); #113/#182 kept (sequenced one-way latches); the other 13 are fill-once value records (headers, CSS cascade, settings, decision outputs, per-card SRS records).
- Single-field tier: of the 20 set+clear latches, 17 are event-driven 2-state machines (leases such as g_sharedWindowInUse and FrameBufferLoan, connection flags such as BlePageTurner::deviceConnected, cache validity such as SleepImageCache::scanned, gesture latches, dirty flags); 3 are parse-time values (Origin.https, Version.valid, VisibleWhen.notEqual).
- Dead control state (dead_state.tsv + zero-write fields in transitions_candidates.txt), registered in crosspoint-reader/docs/FINDINGS.md.

# Manual review (per owner)

- Write index rebuilt (`transitions_fast.py`): unqualified writes in the owner's own files (stem, SDK src/, files defining Owner:: methods), qualified `.f`/`->f` writes anywhere. Fixes two locator bugs found during review (singleton fields written as `APP_STATE.f = …` were missed; files merely calling `Owner::` were over-included).
- All 232 candidate rows and 140 single-field rows were read in `review_compact.txt` / `transitions_single.txt` and their dispositions confirmed. Zero-write fields resolved as: ctor-initialised config, aggregate returns, container push_back, array-element writes, or genuinely dead (registered in FINDINGS.md).
- New defects surfaced by the review: `Activity::renderPending` and `XtcReaderActivity::renderInProgress` never written (phantom-input guard from d0b8a816d disabled); `main.cpp` `activityManagerReady` never set (safe-mode branch unreachable). (Retracted 2026-11-07: `ProgressMapper` `stepCount`/`steps` are set in the `ParagraphStreamer` constructor's member-initializer list, ProgressMapper.cpp:596, which the write index did not count as a write.)

# Function-local machines (`local_machines.tsv`, 49 hits read)

Implicit (14): CssParser.cpp:634-636 comment scanner; Markdown.cpp:897, MarkdownPreprocessor.cpp:163, :740 code/fence trackers; prev-char normalisers Markdown.cpp:317, MarkdownNavigation.cpp:12, MarkdownPreprocessor.cpp:478, PathUtils.cpp:212, RecentBooksActivity.cpp:47; Utf8.cpp:66 combining-mark tracker; FlashcardsStore.cpp:61/75/112 CSV tokenizer (local enum + flags); ParsedText.cpp:255 run grouping; OtaUpdater.cpp:806-807 retry loop; main.cpp:292 power-hold verification.
Explicit local automata (2): LiangHyphenation.cpp:377, ProgressMapper.cpp:221.
Not machines (35): search results, error accumulators, first-iteration/one-way flags, lookahead values.

# Android app (ForkDriftApp/crosspoint-android, app/src/main/java/com/crosspoint/android)

Scope: all 165 Kotlin files read; 48 files hold mutable state (mechanical cross-check), all dispositioned below.
Explicit (not implicit): DeviceSession, ShareUiState, FirmwareCheckState, ConnectStep (but see #5), ShareAction/SharedIntentKind, HubSectionId, AppTab.
Pure models/DTOs (no transitions): device/model/*, DeviceCapabilities, Routes, CalendarEvent.

| # | Owner | Hidden states |
|---|---|---|
| 1 | DeviceCoordinator post-connect | Connected → flags → status → drain → ready (postConnectJob + generation) |
| 2 | DeviceCoordinator offline queues | Empty → Queued → Draining → Drained/Failed |
| 3 | DeviceCoordinator USB-MSC Wi-Fi fallback | Off → Configuring(endpoint=null) → On/Failed |
| 4 | DeviceRepository USB permission | Idle → AwaitingPermission(kind,gen) → Opening → Connected/Denied/Superseded |
| 5 | ConnectViewModel | ConnectStep + bleReady/bleCredentialsSent/connectingKey/mutexKey/activeAttempt/preProvisionHosts |
| 6 | RemoteKeyboardViewModel | polling gate (3 bools) × Hidden/Presenting/Submitting/Dismissed(id) |
| 7 | BleTransport | Disconnected → Connecting → Discovering → MTU → Ready → Writing (nullable conts) |
| 8 | WifiTransport WS upload | Opening → START → READY/sending → DONE/ERROR (`started`, `sender`) |
| 9 | WifiTransport HTTP upload | transfer-mode Switching → Uploading → WS fallback on 404/405 |
| 10 | UsbTransport OTA flash | BEGIN → DATA×N → END/ABORT |
| 11 | DeviceDiscovery | UDP scan supersession (scanJob identity) + BLE scan (callback + timeout job) |
| 12 | Polling loops | Wi-Fi scan, OTA check, Terminus test: Requested → Polling(n) → Settled/TimedOut/Failed |
| 13 | FirmwareUsbState | NoFile/Rejected/Selected/Confirming/Reading/Flashing/Done/Failed |
| 14 | ReaderSettingsViewModel | Clean → Dirty → ConfirmDiscard → Saving → Saved/Queued + load outcome |
| 15 | TodayViewModel | submit result + awaiting-calendar-permission (pendingCalendarText) |
| 16 | TerminusViewModel | saving/testing/pendingClear + form ownership (keepForm) |
| 17 | FilesViewModel | optimistic nav (requested vs committed path, loadRequestId) + which-dialog-open |
| 18 | WifiViewModel | connecting/connectingSsid redundancy; pendingForgetSsid/pendingForgetAll |
| 19 | OutboxViewModel | docs → sleep images → set mode → pin, behind `active` |
| 20 | LogsViewModel | streaming (streamJob) + selection None/Anchored/Ranged |
| 21 | SleepCover/Screenshots/Fonts/WifiFallback/Home | small idle/busy/result machines |
| 22 | ConnectScreen | bluetoothExpanded remembered copy of step state |
| 23 | CatalogsViewModel | form Closed/Adding/Editing(index); unguarded reloads |
| 24 | PokemonViewModel | shared `busy`; selectBook race (no request id); adding form |
| 25 | NotesViewModel | confirm → saving → banner |
| 26 | MaintenanceViewModel | pending → running → result; no re-entry guard |
| 27 | AppSettingsViewModel | confirmForget → forgotten |
| 28 | SessionViewModel | startup auto-reconnect; USB attach → ShowConnect |
| 29 | BooksViewModel + BooksScreen | latest-wins load (requestId + session identity); 4 dialog slots |
| 30 | HomeViewModel | loading/reconnecting; unguarded loadBooks |
| 31 | StagedFileStore | on-disk .part → payload → .meta.tmp → .meta (+ recovery) |
| 32 | UsbTransport port arbitration | log stream vs commands (maintenanceWaiters + ioMutex) |
| 33 | ThemeManager | theme × dark coupling (MATERIAL resolves) |
| 34 | MainActivity | one-shot share intent (intent.action = null) |
| 35 | Composable-local slots | WifiScreen connectTarget/password, OutboxScreen discardFileId, PokemonScreen spriteTarget, LogsScreen showOverflow, ScreenshotsScreen menu, SettingItem expanded |
