> Historical agent report, preserved from `7704917c7:EXECUTOR-REPORT.md`.
> These are the original agent's claims about its August 2026 checkout, not validation of current firmware.

# Plan 117 executor report

Worktree branch `absorb/heap-batch-grok`, started at `855a913e3`. Did not push, merge, or rebase.

## Commits

| SHA | Message |
|---|---|
| `d681dc4aa` | docs: record plan 117 heap baseline |
| `0a6e8e497` | test: cover CssParser::releaseMemory after a stream load |
| `41fc97d2b` | perf: drop per-image delay and gate silent indexing |
| `29c7fbb83` | fix: free the font catalog before a single-family download |
| *(this)* | docs: append plan 117 after-numbers and executor report |

## Upstream mapping

Plan refs: `d8139e960`, `e0253a866`, `9fb247545`, `23aba785c`→`d4d29710c`→`bcd39796d` (+`2d117df01`,`4fa43b188`), `e142e88ce`, `5fbc657ae`, `21414d1f8`, `3ad57bd91`.

| Ref | Status |
|---|---|
| `d8139e960` rule-map release after warm open | **HAVE** — `CssParser::releaseMemory()` already runs on cache-hit and at the end of parse. No production change. Host test added. |
| `9fb247545` rule-container heap precheck | **HAVE** — `canGrowRuleContainers()` |
| `e0253a866` empty-rule skip / CSS cache v8 | **HAVE** — `CSS_CACHE_VERSION` remains 8; not bumped |
| `5fbc657ae` idref lookup | **HAVE** — sorted `itemIndex` + `lower_bound`. Remaining `itemId == idref` is collision verify + empty-index fallback. No OPF host test in tree; full host suite used. |
| `e142e88ce` / `21414d1f8` image-path `delay(50)` | **DONE** — `yield()` after extract |
| `3ad57bd91` deferred silent indexing heap gate | **DONE** — skip unless `heapguard::pressure() == Normal` |
| `bcd39796d` stream manifest to tmp | **HAVE** |
| `2d117df01` free catalog before one-family download | **DONE** |
| `4fa43b188` download cancellation | **HAVE** |
| `d4d29710c` reload OOM / `releaseForNetwork` | **N/A** — `SdCardFontSystem` has no such API; `SdCardFontManager::unloadAll` is private. Not forced. |
| `23aba785c` FontDownload restructure | **SKIPPED** — targeted remaining items suffice; restructure fights this tree |

## Gates

| Gate | Result |
|---|---|
| `bash test/run_host_tests.sh` | pass (exit 0) |
| Simulator before | enter EpubReader **free=165968** largest=20000; Sim heap free=162256 min_free=88936 |
| Simulator after | **identical** — no regression; no gain (parse path already released the map) |
| `scripts/pio-locked.sh run -e default` | **SUCCESS** RAM 39.1% (128116/327680) Flash 91.9% (6023994/6553600) |
| `delay(50)` in ChapterHtmlSlimParser image path | gone |
| `SECTION_FILE_VERSION` / `I18nStrings.cpp` | not touched |

## STOP conditions

None hit. Simulator baseline was repeatable. Rule-map release needed no cache-format bump. FontDownload mapped as HAVE / DONE / N/A / SKIPPED above rather than forced.

## Finding

Simulator writes `css_rules.cache` then still logs `CSS rules cache not found` on the next process (`docs/FINDINGS.md` 2026-08-24T18:05Z). Cache-hit release remains untested in this harness.
