> Historical agent report, preserved from `7704917c7:plans/117-measurements.md`.
> These are the original agent's claims about its August 2026 checkout, not validation of current firmware.

# Plan 117 measurements

Book: `test/epubs/test_tables.epub` (in-repo; 1 stylesheet, 3842 bytes CSS, 86 parsed rules).
A 12 MB CSS-heavier device book was staged but not used for the gate — first-open indexing would blow the smoke timeout.

Simulator binary: `.pio/build/simulator/program` (this worktree has no `platformio.local.ini`).
Persistent SD root: `/tmp/cpr-117-measure/fs`

## Commands

```
scripts/pio-locked.sh run -e simulator

python3 scripts/run_simulator_smoke_test.py --no-build \
  --book test/epubs/test_tables.epub \
  --fs-root /tmp/cpr-117-measure/fs \
  --page-turns 12 --timeout 180
```

`ESP.getMaxAllocHeap()` is the `largest=` field on `[MEM] enter EpubReader` lines (simulator largest-block cap is 20000).
End-of-run `Sim heap:` is after leaving the reader.

## Before (HEAD 855a913e3, no code edits)

| Run | Reader enter free | Reader enter largest | Sim heap free | Sim heap min_free | peak_single_alloc |
|---|---|---|---|---|---|
| 1 cold (cache fill) | 166232 | 20000 | 162248 | 89216 | 23688 |
| 2 warm | 165968 | 20000 | (see run 3) | 88936 | 23688 |
| 3 warm | 165968 | 20000 | 162256 | 88936 | 23688 |

Repeatable warm numbers: **free=165968** at reader enter, **largest=20000**, end-of-run **free=162256 min_free=88936**.

Note: every open logged `CSS rules cache not found` even after `css_rules.cache` (6.5k) existed on disk. Opens took the parse path, which already calls `CssParser::releaseMemory()`. The cache-hit release path was not exercised by this harness.

## After (HEAD 29c7fbb83)

Same command, same `--fs-root`. First smoke failed because leftover `annotations.bin` was 3 bytes (truncated during the earlier disk-full run); removed that file and reran.

| Run | Reader enter free | Reader enter largest | Sim heap free | Sim heap min_free | peak_single_alloc |
|---|---|---|---|---|---|
| 1 warm | 165968 | 20000 | 162256 | 88936 | 23688 |

Repeatable warm numbers unchanged: **free=165968** at reader enter, **largest=20000**, end-of-run **free=162256 min_free=88936**. No regression. No free-heap gain — this book still takes the parse path (`CSS rules cache not found`), which already called `CssParser::releaseMemory()` before the batch.
