> Historical agent report, preserved from `refs/archive/agent-copies/wt-cpr-absorb116-grok:EXECUTOR_REPORT.md`.
> These are the original agent's claims about its August 2026 checkout, not validation of current firmware.

# EXECUTOR_REPORT — plan 116 (tier-1 position + input)

Branch: `absorb/tier1-fixes-grok` (not pushed)

## Commits

| SHA | Message |
|-----|---------|
| `a549c542d` | refactor: extract cacheCurrentSectionPosition helper |
| `75abed7f8` | fix: preserve reading position across shrink reflows |
| `2437c42aa` | fix: swallow confirm release after font picker exits |
| `9ecaecbb2` | fix: mutex-guard remaining CrossPointState accessors |
| `d36e29cf9` | test: cover chapter position restore across reflow |

## STOP notes (did not improvise)

- Restore-block excerpts matched live code; no drift stop.
- KOSync (~line 1555) only sets `nextPageNumber` (no page-count capture). Left as-is so unifying would not change what is cached there.
- `cachedSpineIndex = currentSpineIndex` still appears on the progress-load path (`EpubReaderActivity.cpp:355`) in addition to the helper. That was never one of the five pre-reset snippets.
- `consumeTransparentSleepWakePaint()` stays an unlocked header inline; every accessor in `CrossPointState.cpp` takes a lock.
- Pending open-path / page-turn already had `PendingStateLock` at plan start. Step 4 extended that lock to the sleep-ring accessors and added a separate `std::mutex` for `saveToFile`/`loadFromFile` (settings-twin file lock; not nested with the pending lock).
- Did not port paragraph-index restore; did not touch `lib/Epub/` or `lib/GfxRenderer/`.

## Gates

| Gate | Result |
|------|--------|
| `bash test/run_host_tests.sh` (after restore) | 522/522 pass |
| `bash test/run_host_tests.sh` (with new cases) | **527/527 pass** (5 new `position preserve` cases) |
| Pre-commit firmware (`-e custom` full profile), each commit | SUCCESS. Last: RAM 39.1% (128052/327680), Flash 92.0% (6029436/6553600) |
| `scripts/pio-locked.sh run -e default` | **FAILED ENOSPC** (disk 100% full, 0–595MB free). `CrossPointState.cpp`, `MappedInputManager.cpp`, and `EpubReaderActivity.cpp` started compiling in `default` before the linker/archive ran out of space. Retry after cleanup hit ENOSPC again. |

## Scope

`git status` clean aside from this report. No `I18nStrings.cpp`. No push/merge/rebase.

This tree’s names vs the plan’s CrossPoint spellings: `EpubReaderActivity`, `MappedInputManager`, `CrossPointState`, `FontSelectionActivity`, `test/run_host_tests.sh`. Behavior mapped 1:1.
