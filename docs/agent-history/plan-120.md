> Historical agent report, preserved from `refs/archive/agent-copies/wt-cpr-absorb120-grok:EXECUTOR-REPORT.md`.
> These are the original agent's claims about its August 2026 checkout, not validation of current firmware.

# Plan 120 executor report

Branch: `absorb/settings-adds-grok` (not pushed).
Planned-at: `855a913e3`.

## Commits

| Hash | Subject |
|---|---|
| `cec7f6884` | docs: skip ba0dd3e20 inverted-label split (HAVE i18n, SKIP wiring) |
| `3c2a07c09` | feat: add hideFileExtension setting defaulting to off |
| `98838c919` | feat: append Next/Next side-button layout as value 3 |
| `3d90ce5b7` | feat: add dark-mode shortcut actions to reader power and menu |
| `21fb3d377` | feat: centralize UI long-press at 200ms without changing power-off |
| `3d60dc8b1` | chore: regenerate configurator schema |

## Verdicts

- `ba0dd3e20`: HAVE i18n (`STR_ORIENTATION_INVERTED` already in YAML/`I18nKeys.h`). SKIP wiring — this fork persists orientation by index and still uses `STR_INVERTED` at index 2; applying the upstream option reorder would swap INVERTED/LANDSCAPE_CCW.

## Done criteria

- New key `hideFileExtension` is in `CrossPointSettings.h`, `SettingsSerializer.cpp`, `SettingsList.h`, and `docs/configurator/settings-schema.generated.js`. Default `0` (show extensions).
- Enum values appended only: `SIDE_BUTTON_LAYOUT::NEXT_NEXT = 3`; `SHORT_PWRBTN::TOGGLE_DARK_MODE = 17`; `LONG_PRESS_MENU_ACTION::LONG_MENU_TOGGLE_DARK_MODE = 14`. Existing 0/1/2 and 0–16 / 0–13 unchanged.
- `UI_LONG_PRESS_MS = 200` for reader Confirm quick-actions. `POWER_BUTTON_LONG_PRESS_MS` remains 400.
- Host suite: **528 passed / 0 failed** (4 runs: declaration order + seeds 1, 1337, 31337). Schema `--check` green after regen.
- Firmware: `scripts/pio-locked.sh run -e default` **SUCCESS**.
- `I18nStrings.cpp` not committed.

## Notes

- Local unstaged `scripts/hooks/pre-commit` unset of git env vars before the firmware build is **not** committed (workaround for a pre-commit/index smash; see `docs/FINDINGS.md`).
- Disk filled during the default build. Recovered by adding gitignored `platformio.local.ini` (shared `~/.cache/crosspoint-pio-build`) and deleting idle `.pio/build` dirs in unused worktrees 116/119. No source from those trees was modified.
