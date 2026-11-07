---
title: Implicit state machines inventory
date: 2026-11-07
tags:
  - architecture/state-machine
status: snapshot
---

# Implicit state machines inventory

A snapshot (fork-drift @ 2026-11-07) of every place the firmware and the Android app keep
behaviour-selecting state that is *not* written as one explicit enum + switch. The explicit
runtime machine is documented in [../project-state-machine.md](../project-state-machine.md).

| File | What it is |
|---|---|
| [firmware-per-file.md](firmware-per-file.md) | One section per file, all 797 firmware + SDK files, from a full read of each file |
| [scanner-index.md](scanner-index.md) | Owner/field-level index from a C++ state scanner and a write-site review; also holds the **Android** inventory (35 machines, all 165 Kotlin files read) |

## Kinds

`FLAGS` (several bools encode one mode) · `LATCH` (set by one event, cleared by another) ·
`ONE-WAY` (set once) · `NULLABLE` (which pointer/optional is set encodes the phase) ·
`TOKEN` (generation / request id, latest-wins) · `TIMER` (deadline, debounce, retry-after) ·
`EDGE` (previous-value transition detector) · `PARSER` (streaming parser context) ·
`HYBRID` (explicit enum plus hidden flags that change its transitions) ·
`HANDSHAKE` (cross-task mailbox) · `LOCAL-LOOP` (function-local multi-phase loop) ·
`EXPLICIT` (listed for completeness) · `SUSPECT` (read-never-written or written-never-read).

## Method and coverage

1. **Scanner + write-site index** (Claude): enumerated 5,430 long-lived variables, grouped them
   by owner, and reviewed every candidate owner's write sites. Catches fields precisely but
   reads write sites, not whole files. Known gap: constructor member-initializer lists are not
   counted as writes, so its "never written" tier can include ctor-initialised fields (one such
   false claim, ProgressMapper `stepCount`, is retracted in the index).
2. **Per-file read** (ten agy / Gemini 3.8 Flash runs, ~16K lines each): every line of all 797
   files, coverage checked mechanically (`comm` of file list vs section headers: 0 missing).
   Known gap: names most owners but omits some of their fields (187 of 676 scanner
   machine-owner fields are not mentioned), e.g. `EpubReaderActivity::skipNextButtonCheck` and
   `CrossPointState::showBootScreen`.

The two passes are complementary: use the per-file read for "is anything in this file?" and
the index for "which fields make up this owner's machine?".

Per-file tallies (agy): LATCH 223, EXPLICIT 141, NULLABLE 86, PARSER 82, LOCAL-LOOP 64,
TIMER 57, EDGE 45, TOKEN 41, ONE-WAY 37, FLAGS 31, HANDSHAKE 28, HYBRID 11, SUSPECT 20 (raw
entries; header and .cpp of one owner may both list it). 409 files hold no machine; 35 are
generated data tables.

## Suspect state (each verified against the tree)

| State | Where | Verdict |
|---|---|---|
| `Activity::renderPending`, `XtcReaderActivity::renderInProgress` | `Activity.h:43`, `XtcReaderActivity.h:26` | **Regression**: setters lost after d0b8a816d; phantom page-turn guard inert |
| `activityManagerReady` | `main.cpp:195` | Never set; safe mode always uses the raw-screen fallback |
| `IntervalSelectionActivity::allowPowerAsConfirm` | `IntervalSelectionActivity.h:47` | **Port orphan**: CrossInk's power-as-confirm plumbing (`Activity` virtual + `ActivityManager` → `mappedInput`) never ported; 888880ff4 dropped the `override`; `EpubReaderActivity.cpp:1333` passes `true` to nothing |
| `BackgroundWebServer::sessionBlocked` | `BackgroundWebServer.h:50` | Vestigial: setter removed on purpose in 279177c28; guard and clear remain |
| Duplicate `wsUpload*` globals | `CrossPointWebServer.cpp:90-101` | Dead, shadowed by members |
| `ReaderActivity::currentBookPath` | `ReaderActivity.h:13` | Written 4×, never read |
| `Bitmap::errorCurRow/errorNextRow` | `Bitmap.h:97-98` | Dead since dithering moved to `FloydSteinbergDitherer` (only `delete[]`'d) |
| `EInkDisplay::drawGrayscale`, `_x3GrayState.lastBaseWasPartial` | SDK `EInkDisplay.h:150,172` | Written, never read |
| `HalStorage::initialized` | `HalStorage.h:60` | Never referenced |
| Txt/Xtc `displayTaskHandle`, `exitTaskRequested`, `taskHasExited` | reader headers | Never referenced |
| `showBootScreen`, `updateRequired`, `pendingSubActivityExit`, `longPressFired`, `skipNextButtonCheck`, `wifiActivated` | see FINDINGS | Never referenced |

All are registered in [../FINDINGS.md](../FINDINGS.md); none were fixed by this read-only sweep.
