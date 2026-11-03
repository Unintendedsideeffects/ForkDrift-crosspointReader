# Build Configuration Guide

CrossPoint Reader supports customizable firmware builds, allowing you to include only the features you need and save precious flash memory space on your ESP32-C3 device.

## Table of Contents

- [Quick Start](#quick-start)
- [Feature Reference](#feature-reference)
- [Build Profiles](#build-profiles)
- [Local Build Instructions](#local-build-instructions)
- [GitHub Actions Builds](#github-actions-builds)
- [Flash Memory Considerations](#flash-memory-considerations)
- [Troubleshooting](#troubleshooting)

## Quick Start

### Using the ForkDrift Configurator (Easiest)

1. Visit the [ForkDrift Configurator](https://unintendedsideeffects.github.io/ForkDrift-crosspointReader/configurator/)
2. Select your desired features or choose a profile
3. Click "Build on GitHub Actions"
4. Wait ~5-10 minutes for the build to complete
5. Download the firmware artifact and flash to your device

### Using Command Line (Local Builds)

Run from `crosspoint-reader/` (or use `./build-firmware.sh <profile>` from the ForkDrift monorepo root):

```bash
# Generate configuration for standard profile
uv run python scripts/generate_build_config.py --profile standard

# Build custom firmware
uv run pio run -e custom

# Flash to device
uv run pio run -e custom --target upload
```

### Local Configurator Development

To edit or test the web UI locally:

```bash
cd crosspoint-reader/docs/configurator
npm install   # first time only
npm run dev
```

| URL | Use |
|-----|-----|
| http://localhost:3000/configurator/ | Normal local browser |
| http://\<LAN-IP\>:3000/configurator/ | Cursor embedded browser (if `localhost` fails) |

See [configurator/README.md](configurator/README.md) for schema regeneration, screen-preview workflow, and npm scripts.

## Feature Reference

Run `uv run python scripts/generate_build_config.py --list-features` for the complete CLI key list. Profile defaults below reflect `scripts/generate_build_config.py` as of 2026-05.

### Bookerly Fonts

**Flag:** `ENABLE_BOOKERLY_FONTS`  
**Size Impact:** ~1055KB  
**Default:** Enabled in `standard`; disabled in `full` (full uses CrossInk font packs instead)

Adds the larger Bookerly reading sizes.

**What's included when enabled:**
- Bookerly 12pt, 16pt, 18pt (Regular, Bold, Italic, Bold-Italic)

**What's always included:**
- Noto Serif reading fonts
- Ubuntu 10pt, 12pt (UI fonts)

**When disabled:**
- Bookerly does not appear as a selectable reading family
- The remaining built-in font families continue to work

**Use case:** Disable if you do not use Bookerly and want to save about 800KB.

---

### Noto Sans Fonts

**Flag:** `ENABLE_NOTOSANS_FONTS`  
**Size Impact:** ~1009KB  
**Default:** Enabled in `standard` and `full`

Adds the larger Noto Sans reading sizes.

**What's included when enabled:**
- Noto Sans 12pt, 14pt, 16pt, 18pt (Regular, Bold, Italic, Bold-Italic)

**What's always included:**
- Noto Serif reading fonts
- Ubuntu 10pt, 12pt (UI fonts)

**When disabled:**
- Noto Sans does not appear as a selectable reading family
- The remaining built-in font families continue to work

**Use case:** Disable if you prefer the serif defaults and want to save about 1MB.

---

### OpenDyslexic Font Pack

**Flag:** `ENABLE_OPENDYSLEXIC_FONTS`
**Size Impact:** ~804KB
**Default:** Disabled
**Depends on:** at least one full-charset font pack (`bookerly_fonts`, `notosans_fonts`, `lexenddeca_fonts`, `bitter_fonts`, or `chareink_fonts`); the generator auto-enables a qualifying parent when needed

Adds OpenDyslexic 8pt, 10pt, 12pt, and 14pt fonts.

**Use case:** Enable if you want the OpenDyslexic reading family.

---

### PNG/JPEG Sleep Images

**Flag:** `ENABLE_IMAGE_SLEEP`
**Size Impact:** ~0KB in current measurements
**Default:** Enabled

Enables PNG and JPEG format support for custom sleep screen images.

**What's included when enabled:**
- PNG decoder (using PNGdec library)
- JPEG decoder (using picojpeg library)
- Support for `.png`, `.jpg`, `.jpeg` sleep images

**What's always included:**
- BMP image support (native to display library)
- Cover-based sleep screens (from EPUB covers)

**When disabled:**
- Sleep images folder only accepts `.bmp` files
- PNG/JPEG images in the sleep folder are ignored
- Cover sleep screens still work (covers are converted to display format)

**Use case:** Disable if you only use BMP sleep images or cover-based sleep screens.

---

### Book Images

**Flag:** `ENABLE_BOOK_IMAGES`
**Size Impact:** ~0KB
**Default:** Enabled

Controls inline image rendering inside EPUB and Markdown books.

**When enabled:**
- `<img>` content in EPUB chapters is rendered inline
- Markdown image syntax (`![alt](path)`) renders inline images when supported

**When disabled:**
- Inline images are replaced with fallback text labels
- Text layout, navigation, and chapter rendering remain available

**Use case:** Disable for text-only reading behavior or to troubleshoot problematic inline image content.

---

### Markdown/Obsidian

**Flag:** `ENABLE_MARKDOWN`
**Size Impact:** ~191KB
**Default:** Disabled in `standard`, enabled in `full`

Full Markdown rendering with Obsidian vault compatibility.

**What's included when enabled:**
- Markdown parser (md4c library)
- HTML renderer for Markdown
- Obsidian-specific features:
  - Wikilinks (`[[Page]]`)
  - Callouts (note, warning, tip, etc.)
  - Embedded notes
  - Metadata frontmatter
- Markdown extensions:
  - Tables
  - Task lists
  - Strikethrough
  - Footnotes

**When disabled:**
- `.md` files show "Markdown support not available" message
- Todo feature defaults to `.txt` format instead of `.md`
- Obsidian vaults cannot be opened

**Use case:** Disable if you only read EPUB/TXT files and never use Markdown notes.

---

### KOReader Sync

**Flag:** `ENABLE_KOREADER_SYNC`
**Size Impact:** ~2KB
**Default:** Disabled
**Depends on:** `ENABLE_INTEGRATIONS`

Syncs reading progress with KOReader-compatible metadata.

**When disabled:**
- KOReader sync actions are unavailable
- Core EPUB/TXT/Markdown reading is unaffected

**Use case:** Enable only if you actively use KOReader sync flows.

---

### OPDS Support (Calibre wireless libraries)

**Flag:** `ENABLE_CALIBRE_SYNC`
**CLI key:** `calibre_sync`
**Size Impact:** ~0KB
**Default:** Disabled
**Depends on:** `ENABLE_INTEGRATIONS`

OPDS catalog browser for Calibre wireless libraries and other OPDS servers.

**When disabled:**
- OPDS catalog browsing is unavailable
- Core reader behavior is unchanged

**Use case:** Enable when you browse Calibre or other OPDS libraries from the device.

---

### OPDS (BookLore)

**Flag:** `ENABLE_OPDS`
**CLI key:** `opds`
**Size Impact:** ~0KB
**Default:** Disabled
**Depends on:** `ENABLE_CALIBRE_SYNC` (which requires `ENABLE_INTEGRATIONS`)

BookLore server integration for OPDS browsing and downloads.

**Use case:** Enable when you use BookLore alongside the OPDS catalog browser.

---

### Books Tab UI (Phase 2 skeleton)

**Flag:** `ENABLE_BOOKS_TAB_UI`
**CLI key:** `books_tab_ui`
**Size Impact:** ~0KB (unmeasured skeleton)
**Default:** Disabled
**Depends on:** `ENABLE_OPDS`

Opt-in Books container with a tab strip hosting the recent-books grid and OPDS
browser. Recent, Files, and Settings remain reserved and hidden until later
phases. The ON build is intentionally operator-gated while lifecycle and
device memory behavior are validated.

---

### Integrations Base

**Flag:** `ENABLE_INTEGRATIONS`
**Size Impact:** ~0KB
**Default:** Disabled

Shared runtime hooks required by remote sync integrations.

**When disabled:**
- KOReader and Calibre sync features are forced off
- Core reading behavior is unchanged

**Use case:** Enable only when you need KOReader sync and/or Calibre OPDS flows.

---

### Background Web Server

**Flag:** `ENABLE_BACKGROUND_SERVER`
**Size Impact:** ~4KB
**Default:** Enabled

Runs the WiFi file management server outside the File Transfer screen. The radio is always off while a book is open: an EPUB load needs the ~43 KB the radio and server hold.

**Sub-feature — Smart Network Sessions (`ENABLE_SMART_NETWORK`, default on):** adds the *Background Server: Off / Smart* setting. With Smart, WiFi comes up only for a session:

- **Book closed:** connect, run due jobs (Terminus, library shelf, clock sync), serve files, then turn the radio off after 2 minutes with no request or upload.
- **USB plugged in:** the server stays up while powered and no book is open.

There is no resident radio and no connect at boot. Requires `background_server`.

**When disabled:**
- The server runs only on the File Transfer screen
- Minimal power/memory impact

#### Tailscale subnet-router access

No native Tailscale client runs on the reader. The reader remains an ordinary LAN device; a separate Tailscale subnet
router must advertise the reader's LAN subnet to the tailnet. Approve the advertised route, use tailnet ACLs to limit
which users and devices can reach the reader, and connect to the reader by its LAN IP address. mDNS and `.local` names
generally do not cross routed tailnet subnet boundaries.

For remote access, **Only on Charge** is the recommended Background Server setting. **Always** improves availability
away from USB power but increases battery use. Deep sleep or any state that turns WiFi off makes the reader unreachable.
While the web server is running, `GET /health` returns `{"status":"ok"}` without exposing device or network details.

---

### Remote Control

**Flag:** `ENABLE_REMOTE_CONTROL`
**Size Impact:** ~3KB
**Default:** Enabled

Compile-gates the HTTP remote-control APIs:

- **HTTP:** `POST /api/open-book` (open a book by SD path) and `POST /api/remote/button` (page forward/back)

**When disabled:**
- Those HTTP routes are not registered
- `RemoteControlApi` module is not compiled in
- Android and other clients that try these endpoints get 404

**When enabled:**
- Open Book and Page Turn are always available as sub-features
- Remote Keyboard Input can be added on top as a separate optional feature

**Use case:** Disable if you want to prevent any remote-control surface entirely, e.g. for a shared or untrusted network environment.

---

### Remote Keyboard Input

**Flag:** `ENABLE_REMOTE_KEYBOARD_INPUT`
**Size Impact:** ~12KB
**Default:** Enabled

Adds a modular remote text-entry path for any on-device keyboard prompt:

- Prefers the Android companion app when it is already connected over WiFi
- Falls back to a browser page at `/remote-input` with a QR code shown on-device
- Starts a temporary hotspot automatically when WiFi is unavailable so the browser fallback remains reachable
- Exposes the `remote_keyboard_input` capability in `/api/plugins`

**When disabled:**
- Keyboard entry always stays on-device
- `/remote-input` and `/api/remote-keyboard/*` routes are not registered
- Android and browser clients will not discover remote keyboard support

**Use case:** Keep enabled if you want faster password/search/text entry from the Android app or a nearby browser.

---

### WiFi Clock

**Flag:** `ENABLE_WIFI_CLOCK`
**Size Impact:** ~2KB
**Default:** Enabled in `standard` and `full`

Adds the NTP-backed Roman numeral clock label used by the home header and status overlays.

**When enabled:**
- Syncs time over WiFi with NTP
- Shows a quarter-hour Roman clock label when system time is valid

**When disabled:**
- Roman clock labels are hidden from the UI
- Downstream clock-based optional features are unavailable

**Use case:** Keep enabled if you want any on-device WiFi-synced clock display.

---

### Roman Clock Sleep Screen

**Flag:** `ENABLE_ROMAN_CLOCK_SLEEP`
**Size Impact:** ~1KB
**Default:** Enabled in `standard` and `full`
**Depends on:** `ENABLE_WIFI_CLOCK`

Adds a dedicated sleep-screen mode that renders the existing WiFi clock as large block Roman numerals.

**When enabled:**
- The Settings screen gains a `Roman Clock` sleep-screen option
- Sleep mode can show the current quarter-hour Roman clock on a clean full-screen layout

**When disabled:**
- Existing sleep-screen options remain unchanged
- WiFi Clock still works in the header/status bar if enabled

**Use case:** Enable when you want the sleep screen itself to act as a minimalist Roman numeral clock.

---

### Haiku Clock Sleep Screen

**Flag:** `ENABLE_HAIKU_CLOCK`
**CLI key:** `haiku_clock_sleep`
**Size Impact:** ~23KB
**Default:** Enabled in `standard` and `full`
**Depends on:** `ENABLE_WIFI_CLOCK`

Quarter-hourly sleep screen that shows syllable-accurate, time-mentioning haikus on e-ink.

**Use case:** Enable for a literary alternative to the Roman numeral sleep clock.

---

### Home Media Picker

**Flag:** `ENABLE_HOME_MEDIA_PICKER`
**Size Impact:** ~0KB
**Default:** Enabled

Replaces the classic Home list selector with a streamlined media-style layout:

- Left/Right controls the horizontal recent-book shelf
- Up/Down controls the vertical action menu
- Confirm opens the highlighted menu action

**When disabled:**
- Home screen uses the legacy "Continue Reading + vertical menu" layout
- Navigation falls back to single-axis menu selection

**Use case:** Disable if you prefer the legacy Home behavior.

---

### Wallpaper Converter

**Flag:** `ENABLE_WEB_WALLPAPER_PLUGIN`
**Size Impact:** ~3KB
**Default:** Disabled

Serves a browser-side image converter at `/plugins/wallpaper`.

**What it does (all in the browser — no device CPU involved):**
- Load any photo, artwork, or screenshot from your phone or desktop
- Resize and center-crop to 480×800
- Convert to grayscale and apply a dithering algorithm suited to e-ink (Atkinson, Floyd-Steinberg, or simple threshold)
- Preview the 1-bit result before uploading
- Upload the result as a proper 1-bit monochrome BMP (~48 KB) to `/sleep/wallpaper.bmp`
- Or download the BMP directly to flash via USB

**When disabled:**
- `/plugins/wallpaper` route is not registered
- Custom image sleep screens still work; you just need to transfer the BMP to the SD card manually

**Use case:** Enable when you want an easy in-browser tool to turn any photo into a sleep screen without needing a separate image editor or manual SD card access.

---

### Pokemon Wallpaper Plugin

**Flag:** `ENABLE_POKEMON_WALLPAPER_PLUGIN`
**Size Impact:** ~34KB
**Default:** Disabled

Adds an optional browser-side Pokemon wallpaper generator page at `/plugins/pokemon-wallpaper`:

- Runs in the browser, not on the device CPU
- Generates grayscale X4 wallpapers from PokeAPI data
- Uploads directly to `/sleep/pokedex` using the existing web upload API
- Can optionally use a baked local cache for offline / low-latency firmware previews

Optional baked cache workflow:

1. Export `pokemon_cache.json` from the companion `pokedex.html` tool.
2. Run `python scripts/inject_pokemon_cache.py /path/to/pokemon_cache.json`
3. Build normally with `uv run pio run`

The cache is stored in a local sidecar file and injected during `scripts/build_html.py`;
the source `PokemonWallpaperPluginPage.html` stays unchanged.

**When disabled:**
- `/plugins/pokemon-wallpaper` route is not registered
- Files page does not show the Pokedex plugin launcher button

**Use case:** Enable when you want integrated Pokemon wallpaper creation in the device web UI.

---

### Pokemon Party

**Flag:** `ENABLE_POKEMON_PARTY`
**Size Impact:** ~4KB
**Default:** Disabled
**Depends on:** None

Builds on the recent-books cache to create a lightweight
Pokemon companion layer:

- Adds per-book `pokemon.json` sidecars in the existing book cache
- Exposes `GET`/`PUT`/`DELETE /api/book-pokemon`
- Extends `/api/recent` with saved Pokemon metadata plus real cached progress
- Turns recent books into a six-slot party surface in the Fork Drift home flow
- Bakes per-book cover+sprite visuals into `/sleep/pokedex/party` for both the recent-party slots and the sleep screen when a Pokemon is assigned from the web UI

**When disabled:**
- `/api/book-pokemon` routes are not registered
- The device Settings `Pokedex` shortcut is hidden
- `/plugins/pokemon-wallpaper` remains just the wallpaper/plugin surface when the wallpaper plugin is enabled

**Use case:** Enable when you want recent books to behave like a Pokemon party,
with reading progress driving level and evolution state.

---

### Dictionary Lookup

**Flag:** `ENABLE_DICTIONARY`
**Size Impact:** ~5KB
**Default:** Disabled
**Depends on:** None

In-reader dictionary lookup over an SD card dictionary.

**Requires a data file on the SD card:** `/dictionary/en.dict` — a sorted, tab-separated `headword<TAB>definition`
file. Generate it from a public-domain source with `scripts/generate_dictionary.py` (defaults to Webster's 1913) and
copy the result to the SD card. The file MUST be sorted by the firmware's case-fold-ASCII key — the generator does this
and self-checks it; do not hand-edit/re-sort the file with other tools. Without this file the menu item is hidden.
Enabled in the `full` profile.

```bash
python scripts/generate_dictionary.py --source /path/to/webster.json --out dist/dictionary/en.dict
# then copy dist/dictionary/en.dict -> <SD>/dictionary/en.dict   (use --sample 200 for a quick test dict)
```

**When disabled:**
- Dictionary lookup option is hidden from reader menus

**Use case:** Enable if you want to select words while reading to see their definitions.

---

### Global Landscape

**Flag:** `ENABLE_GLOBAL_LANDSCAPE`  
**Size Impact:** ~2KB  
**Default:** Disabled  
**Depends on:** None  

Rotate the entire UI (menus, settings, library) to landscape (not just the reader). Opt-in; off by default.

**When disabled:**
- The interface defaults to Portrait mode outside of reading.

**Use case:** Enable if you want the entire UI to support landscape orientation.

---

### Configurable Double-tap Action

**Flag:** `ENABLE_DOUBLE_TAP_ACTION`  
**Size Impact:** <1KB  
**Default:** Enabled  
**Depends on:** None  

Makes the power-button double-tap action configurable via Settings → Controls → Double-tap Action.

The double-tap state machine is only active when the short-press action is set to **Select** or the dual-side button layout is in use. Double-tap defaults to **Refresh Screen**; the legacy **Back** behaviour is available as the "Back" option.

**When disabled:**
- Double-tap always navigates back (original hardcoded behaviour).
- No "Double-tap Action" setting is exposed.

**Use case:** Leave enabled (default). Disable only for minimal builds that must shave every byte.

---

### Anki Support

**Flag:** `ENABLE_ANKI_SUPPORT`  
**Size Impact:** ~30KB  
**Default:** Disabled  
**Depends on:** Text Selection (and transitively EPUB Support)

Select a word or phrase while reading; it becomes the card front and its surrounding sentence becomes the back. Browse, edit, and export cards from the web UI.

---

### Annotations

**Flag:** `ENABLE_ANNOTATIONS`  
**Size Impact:** ~3KB  
**Default:** Enabled  
**Depends on:** `ENABLE_TEXT_SELECTION`  

Persistent highlights: select text in the reader and keep it highlighted across sessions, per book. Relayout-tolerant (highlights re-anchor by text after font/margin changes). Inspired by Inx (github.com/obijuankenobiii/inx, MIT).

---

### Bitter Fonts

**Flag:** `ENABLE_BITTER_FONTS`  
**Size Impact:** ~1177KB  
**Default:** Disabled  
**Depends on:** None  

Bitter — a serif designed for on-screen reading with sturdy letterforms. 12–18pt, 4 styles.

---

### BLE WiFi Provisioning

**Flag:** `ENABLE_BLE_WIFI_PROVISIONING`  
**Size Impact:** ~187KB  
**Default:** Enabled  
**Depends on:** `ENABLE_WEB_WIFI_SETUP`  

Initial WiFi setup via Bluetooth LE.

---

### BLE Page Turner

**Flag:** `ENABLE_BLE_PAGE_TURNER`  
**Size Impact:** ~186KB  
**Default:** Enabled (on supported hardware)  
**Depends on:** None  

BLE HID Keyboard emulation to remotely turn pages on iOS/Android devices.

---

### Bookmarks

**Flag:** `ENABLE_BOOKMARKS`  
**Size Impact:** ~2KB  
**Default:** Enabled  
**Depends on:** `ENABLE_EPUB_SUPPORT`, `ENABLE_MARKDOWN`, or `ENABLE_XTC_SUPPORT`  

Bookmarks: save specific positions in books to quickly jump back to them later.

---

### Chare Ink Fonts

**Flag:** `ENABLE_CHAREINK_FONTS`  
**Size Impact:** ~1029KB  
**Default:** Disabled  
**Depends on:** None  

Chare Ink — a monospaced-flavoured reading font tuned for e-ink displays. 12–18pt, 4 styles.

---

### Dark Mode

**Flag:** `ENABLE_DARK_MODE`  
**Size Impact:** <1KB  
**Default:** Enabled  
**Depends on:** None  

System-wide inverted color scheme.

---

### EPUB Support

**Flag:** `ENABLE_EPUB_SUPPORT`  
**Size Impact:** ~147KB  
**Default:** Enabled  
**Depends on:** None  

EPUB e-book reader with CSS and chapter navigation.

---

### Flow Theme

**Flag:** `ENABLE_FLOW_THEME`  
**Size Impact:** ~4KB  
**Default:** Disabled  
**Depends on:** `ENABLE_LYRA_THEME`  

Flow UI theme with Casio-style today stats clock and 3D cover layout.

---

### Focus Reading

**Flag:** `ENABLE_FOCUS_READING`  
**Size Impact:** <1KB  
**Default:** Enabled  
**Depends on:** `ENABLE_EPUB_SUPPORT` or `ENABLE_MARKDOWN`  

Bionic reading / focus reading mode that bolds word beginnings to speed up reading.

---

### Global Status Bar

**Flag:** `ENABLE_GLOBAL_STATUS_BAR`  
**Size Impact:** <1KB  
**Default:** Enabled  
**Depends on:** None  

Displays a global status bar on top of the UI containing battery status, clock, and connection status.

---

### Guide Dots

**Flag:** `ENABLE_GUIDE_DOTS`  
**Size Impact:** <1KB  
**Default:** Enabled  
**Depends on:** `ENABLE_EPUB_SUPPORT` or `ENABLE_MARKDOWN`  

Inserts an interpunct between every word to make word boundaries explicit.

---

### Hyphenation

**Flag:** `ENABLE_HYPHENATION`  
**Size Impact:** ~350KB  
**Default:** Enabled  
**Depends on:** `ENABLE_EPUB_SUPPORT`  

Language-aware hyphenation for justified EPUB text.

---

### Lexend Deca Fonts

**Flag:** `ENABLE_LEXENDDECA_FONTS`  
**Size Impact:** ~824KB  
**Default:** Disabled  
**Depends on:** None  

Lexend Deca — a reading-optimised sans-serif from the Lexend project. 12–18pt, 4 styles.

---

### Lua Plugins

**Flag:** `ENABLE_LUA_PLUGINS`  
**Size Impact:** ~154KB  
**Default:** Disabled  
**Depends on:** None  

Dynamic Lua 5.4 scripting VM and plugin system loaded from SD card.

---

### Lyra Theme

**Flag:** `ENABLE_LYRA_THEME`  
**Size Impact:** <1KB  
**Default:** Enabled  
**Depends on:** None  

Alternative UI theme with refined spacing and layout.

---

### Minimal Theme

**Flag:** `ENABLE_MINIMAL_THEME`  
**Size Impact:** <1KB  
**Default:** Enabled  
**Depends on:** `ENABLE_LYRA_THEME`  

Minimal UI theme for home screen and navigation (requires Lyra Theme).

---

### Notes

**Flag:** `ENABLE_NOTES`  
**Size Impact:** ~4KB  
**Default:** Enabled  
**Depends on:** None  

Line-based /notes.txt store with API, optional home app, and sleep-screen mode.

---

### OTA Updates

**Flag:** `ENABLE_OTA_UPDATES`  
**Size Impact:** ~3KB  
**Default:** Enabled  
**Depends on:** None  

Over-the-air firmware updates via WiFi.

---

### Per-Book Settings

**Flag:** `ENABLE_PER_BOOK_SETTINGS`  
**Size Impact:** ~3KB  
**Default:** Enabled  
**Depends on:** `ENABLE_EPUB_SUPPORT`  

Override reader settings (font, size, spacing, margins, alignment...) for a single book via a toggle in the reader options; globals stay untouched. Inspired by Inx (github.com/obijuankenobiii/inx, MIT).

---

### Reading Stats

**Flag:** `ENABLE_READING_STATS`  
**Size Impact:** ~12KB  
**Default:** Enabled  
**Depends on:** None  

Tracks reading time, pages turned, and completion status. Enables "Mark Finished" and book statistics screen.

---

### Terminus Sleep Screen

**Flag:** `ENABLE_TERMINUS_SLEEP`  
**Size Impact:** ~1KB
**Default:** Enabled in `standard` and `full` profiles
**Depends on:** `ENABLE_BACKGROUND_SERVER`, `ENABLE_IMAGE_SLEEP`

Gates Terminus (TRMNL BYOS) integration: credential storage, on-device web setup, PNG dashboard downloads,
and sleep-screen pinning. While connected, polling follows the server-provided refresh interval.

**Charging dashboard:** when Terminus is the sleep screen and the device goes idle (sleep timeout) on USB
power, it shows the live dashboard instead of deep-sleeping and refreshes it in place on the server's
`refresh_rate` (60 s retry after a failure). Back returns to the book or Home that was open; unplugging hands
over to the normal Terminus sleep screen. Explicit sleep (power button, reader menu) still deep-sleeps, and
Timed Sleep Refresh then covers USB power as before.

---

### Text Selection

**Flag:** `ENABLE_TEXT_SELECTION`  
**Size Impact:** ~3KB  
**Default:** Enabled  
**Depends on:** `ENABLE_EPUB_SUPPORT`  

In-reader highlight cursor: select words/spans on the page, then look up in the dictionary, add to Anki, or save to per-book Markdown notes on the SD card.

---

### Timed Sleep Refresh

**Flag:** `ENABLE_TIMED_SLEEP_REFRESH`  
**Size Impact:** ~1KB  
**Default:** Enabled if any contributing sleep feature is present  
**Depends on:** `ENABLE_TERMINUS_SLEEP`, `ENABLE_ROMAN_CLOCK_SLEEP`, or `ENABLE_HAIKU_CLOCK`  

Timed sleep refresh: wake on USB power at a user-set interval to silently re-render the sleep screen (Terminus image, Roman Clock, or Haiku Clock). Auto-enabled when any contributing feature is present; overridable.

---

### Todo Planner

**Flag:** `ENABLE_TODO_PLANNER`  
**Size Impact:** ~16KB  
**Default:** Enabled  
**Depends on:** None  

Standalone daily TODO/agenda planner with .md/.txt fallback and web quick-entry.

---

### TRMNL Switch

**Flag:** `ENABLE_TRMNL_SWITCH`  
**Size Impact:** <1KB  
**Default:** Disabled  
**Depends on:** None  

Gates the boot-partition switch into a co-installed TRMNL firmware.

---

### Visual Covers

**Flag:** `ENABLE_VISUAL_COVER_PICKER`  
**Size Impact:** <1KB  
**Default:** Enabled  
**Depends on:** None  

Grid-based book explorer with thumbnails.

---

### Web WiFi Setup

**Flag:** `ENABLE_WEB_WIFI_SETUP`  
**Size Impact:** ~3KB  
**Default:** Enabled  
**Depends on:** None  

Manage WiFi networks directly from the web interface.

---

### XTC Support

**Flag:** `ENABLE_XTC_SUPPORT`  
**Size Impact:** ~23KB  
**Default:** Enabled  
**Depends on:** None  

XTC format reader with chapter navigation.

---

## Build Profiles

### Lean Profile

**Size:** ~2.4MB (generator estimate; all optional flags off)

```bash
uv run python scripts/generate_build_config.py --profile lean
```

**Profile behavior:** Starts from a minimal `custom` environment with every optional feature flag disabled.

**Best for:**
- A smallest-possible baseline
- Custom builds where you want to add features back explicitly
- Maximum flash headroom

---

### Standard Profile (Recommended)

**Size:** ~5.6MB

```bash
uv run python scripts/generate_build_config.py --profile standard
```

**Features:**
- ✓ Bookerly Fonts
- ✓ Noto Sans Fonts
- ✓ PNG/JPEG Sleep
- ✓ Book Images
- ✓ EPUB Support
- ✓ Hyphenation
- ✓ XTC Support
- ✓ Lyra Theme
- ✓ Minimal Theme
- ✓ OTA Updates
- ✓ Reading Stats
- ✗ Markdown/Obsidian
- ✗ Integrations Base
- ✗ KOReader Sync
- ✗ OPDS Support
- ✗ OPDS (BookLore)
- ✓ Background Server
- ✓ Background Server On Charge
- ✗ Background Server Always
- ✓ Web WiFi Setup
- ✓ Remote Control
- ✓ Remote Keyboard Input
- ✓ Home Media Picker
- ✓ BLE WiFi Provisioning
- ✓ User Fonts
- ✓ Dark Mode
- ✓ WiFi Clock
- ✓ Roman Clock Sleep Screen
- ✓ Haiku Clock Sleep Screen
- ✗ Wallpaper Converter
- ✗ Pokemon Wallpaper Plugin
- ✗ Pokemon Party

**Best for:**
- Most users
- Good balance of features and flash space
- Includes essential reading features plus background file access

---

### Full Profile

**Size:** ~5.6MB (CrossInk font packs instead of Bookerly/Noto; still within the 6MB app slot)

```bash
uv run python scripts/generate_build_config.py --profile full
```

**Features:**
- ✗ Bookerly Fonts
- ✗ Noto Sans Fonts
- ✓ Lexend Deca Fonts
- ✓ Chare Ink Fonts
- ✗ OpenDyslexic Font Pack
- ✓ PNG/JPEG Sleep
- ✓ Book Images
- ✓ Markdown/Obsidian
- ✓ Integrations Base
- ✓ KOReader Sync
- ✓ OPDS Support
- ✓ OPDS (BookLore)
- ✗ Books Tab UI (Phase 2 skeleton)
- ✓ EPUB Support
- ✓ Hyphenation
- ✓ XTC Support
- ✓ Lyra Theme
- ✓ Minimal Theme
- ✓ OTA Updates
- ✓ Todo Planner
- ✓ Anki Support
- ✓ Reading Stats
- ✓ Focus Reading
- ✓ Guide Dots
- ✓ Background Server
- ✓ Background Server On Charge
- ✓ Background Server Always
- ✓ Remote Control
- ✓ Remote Keyboard Input
- ✓ Home Media Picker
- ✓ Visual Covers
- ✓ User Fonts
- ✓ Web WiFi Setup
- ✓ BLE WiFi Provisioning
- ✓ Dark Mode
- ✓ WiFi Clock
- ✓ Roman Clock Sleep Screen
- ✓ Haiku Clock Sleep Screen
- ✓ Wallpaper Converter
- ✓ Pokemon Wallpaper Plugin
- ✓ Pokemon Party

**Best for:**
- Users who want most built-in features
- Devices with adequate flash space remaining
- Power users who use Markdown/Obsidian and CrossInk reading fonts

---

## Local Build Instructions

From the ForkDrift monorepo root you can build predefined profiles without changing directory:

```bash
./build-firmware.sh standard
```

See [BUILD.md](../../BUILD.md) for the full wrapper reference (clean, flash, `all` profiles).

### Prerequisites

- `uv` plus the pinned Python/PlatformIO toolchain (`uv sync --frozen`)
- VS Code + PlatformIO IDE is optional for editor integration
- Python 3.11+
- USB-C cable for flashing

### Generate Configuration

The `generate_build_config.py` script creates a `platformio-custom.ini` file with your selected features.

**Using profiles:**
```bash
# Lean build
uv run python scripts/generate_build_config.py --profile lean

# Standard build
uv run python scripts/generate_build_config.py --profile standard

# Full build
uv run python scripts/generate_build_config.py --profile full
```

**Custom feature selection:**
```bash
# Start from lean, add specific features
uv run python scripts/generate_build_config.py --profile lean --enable bookerly_fonts --enable notosans_fonts

# Start from full, remove specific features
uv run python scripts/generate_build_config.py --profile full --disable markdown

# Enable only markdown
uv run python scripts/generate_build_config.py --enable markdown

# Enable KOReader sync (auto-enables integrations base)
uv run python scripts/generate_build_config.py --enable koreader_sync
```

**List available features:**
```bash
uv run python scripts/generate_build_config.py --list-features
```

**Profile naming behavior:** `--profile <name>` starts from that preset; adding `--enable` or `--disable` writes a generated `<profile>+overrides` custom profile to `platformio-custom.ini`. If you only pass feature toggles, the generated profile is `custom`. Enabling `opendyslexic_fonts` auto-enables at least one qualifying parent font pack (`bookerly_fonts`, `notosans_fonts`, `lexenddeca_fonts`, `bitter_fonts`, or `chareink_fonts`).

### Build and Flash

```bash
# Build the custom firmware
uv run pio run -e custom

# Build and flash in one command
uv run pio run -e custom --target upload

# Build and monitor serial output
uv run pio run -e custom --target upload --target monitor
```

### Verify Build Size

After building, check the firmware size:

```bash
# Intermediate build output (platformio.local.ini build_dir)
ls -lh ~/.cache/crosspoint-pio-build/custom/firmware.bin

# Or use PlatformIO
uv run pio run -e custom -t size
```

---

## GitHub Actions Builds

GitHub Actions provides cloud-based builds without requiring local build tools.

### Using the ForkDrift Configurator

1. Go to the [ForkDrift Configurator](https://unintendedsideeffects.github.io/ForkDrift-crosspointReader/configurator/)
2. Configure your features
3. Click "Build on GitHub Actions"
4. Sign in to GitHub if prompted
5. Run the workflow
6. Wait for the build (typically 5-10 minutes)
7. Download the artifact from the Actions page

> **Note on the Fork:** The web configurator and automated builds are primarily supported on the `fork-drift` branch of this fork. For more details on our branch management and relationship with upstream, see [fork-strategy.md](fork-strategy.md).

### Manual Workflow Trigger

1. Go to your fork's Actions tab
2. Select "Build Custom Firmware" workflow
3. Click "Run workflow"
4. Select your branch
5. Choose profile or toggle individual features
6. Click "Run workflow"
7. Wait for completion
8. Download the generated custom-firmware artifact package

### Artifact Contents

The downloaded artifact contains:
- `firmware-YYYYMMDD-SHA.bin` - Flash this to your device
- `partitions.bin` - Partition table (usually not needed for OTA)
- `platformio-custom.ini` - Configuration used for this build
- `build-metadata.json` - Commit/profile/feature-set metadata for the package

---

## Flash Memory Considerations

### ESP32-C3 Flash Layout

The ESP32-C3 in the Xteink X4 has:
- **Total flash:** 16MB
- **Available for firmware:** ~6.4MB
- **Firmware partition:** 6MB (0x600000 bytes)
- **OTA partition:** 6MB (second firmware slot)

### Size Guidelines

| Build Type | Size | Flash Usage | Books Space |
|------------|------|-------------|-------------|
| Lean | ~2.4MB | 38% | Maximum |
| Standard | ~5.6MB | 87% | Good |
| Full | ~5.6MB | 87% | Good |

*Note: Standard and full profiles currently estimate to similar sizes because full swaps Bookerly/Noto for CrossInk fonts while adding Markdown, integrations, and plugins. Verify on hardware before deploying.

### Tips for Managing Flash Space

1. **Start with Standard profile** - best balance for most users
2. **Disable unused features** - save space for more books
3. **Use BMP sleep images** - if you don't need PNG/JPEG
4. **Skip optional font packs first** - OpenDyslexic (~804KB), Lexend Deca (~824KB), Chare Ink (~1029KB), and Bitter (~1177KB) are the largest single optional packs
5. **Monitor OTA updates** - custom builds may be larger than default

---

## Troubleshooting

### Build Fails with "firmware.bin is too large"

**Problem:** The configured features result in firmware larger than the partition.

**Solutions:**
1. Disable one or more features
2. Use a smaller profile (Standard instead of Full)
3. Specifically disable large optional packs such as OpenDyslexic or BLE provisioning

Example:
```bash
uv run python scripts/generate_build_config.py --profile standard
```

### Feature Not Working After Flash

**Problem:** A feature you expected to be enabled isn't working.

**Check:**
1. Verify the feature was enabled in `platformio-custom.ini`
2. Rebuild and flash again
3. Clear device settings (may have cached old behavior)

### Markdown Files Show Error

**Problem:** "Markdown support not available" message appears.

**Cause:** `ENABLE_MARKDOWN=0` in your build.

**Solution:** Rebuild with Markdown enabled:
```bash
uv run python scripts/generate_build_config.py --enable markdown
uv run pio run -e custom --target upload
```

### Sleep Images Not Loading

**Problem:** PNG/JPEG sleep images not displaying.

**Cause:** `ENABLE_IMAGE_SLEEP=0` in your build.

**Solutions:**
1. Rebuild with image sleep enabled:
   ```bash
   uv run python scripts/generate_build_config.py --enable image_sleep
   uv run pio run -e custom --target upload
   ```
2. Or convert your images to BMP format (works in all builds)

### GitHub Actions Build Fails

**Problem:** Workflow fails during build.

**Common causes:**
1. Invalid feature combination (rare)
2. Branch has compilation errors
3. Repository not properly forked

**Solutions:**
1. Check the Actions log for specific errors
2. Try a known-good profile (standard)
3. Ensure your fork is up to date with upstream

### How to Check Current Build Configuration

Current ways to inspect the active feature set:

1. Query `GET /api/plugins` while the web server is running
2. Check your local `platformio-custom.ini` file
3. Check the GitHub Actions build summary or `build-metadata.json` from a custom build artifact

---

## Advanced Usage

### Modifying Build Flags Directly

If you need fine-grained control, edit `platformio-custom.ini` directly:

```ini
[env:custom]
extends = base
build_flags =
  ${base.build_flags}
  -DCROSSPOINT_VERSION="${crosspoint.version}-custom"
  -DENABLE_BOOKERLY_FONTS=1
  -DENABLE_NOTOSANS_FONTS=1
  -DENABLE_IMAGE_SLEEP=1
  -DENABLE_BOOK_IMAGES=1
  -DENABLE_MARKDOWN=0
  -DENABLE_INTEGRATIONS=0
  -DENABLE_KOREADER_SYNC=0
  -DENABLE_CALIBRE_SYNC=0
  -DENABLE_BACKGROUND_SERVER=0
  -DENABLE_HOME_MEDIA_PICKER=1
  -DENABLE_POKEMON_WALLPAPER_PLUGIN=0
```

### Adding Your Own Feature Flags

`config/features.yaml` is the single source of truth for compile-time feature flags, `FeatureCatalog` descriptors, build profiles, and configurator metadata. `include/FeatureFlags.h`, `src/core/features/FeatureCatalog.cpp`, `docs/configurator/features.generated.js`, and `config/profile-matrix.generated.json` are **generated artifacts** — never hand-edit them.

To add a new optional feature:

1. Declare the feature in `config/features.yaml` under `features:` (and add its key to `compile.catalog_order` if `in_catalog: true`, plus any compile-time dependency rules under `compile.constraints:`):
   ```yaml
   my_feature:
     macro: ENABLE_MY_FEATURE
     label: My Feature
     description: My custom feature
     estimated_size_kib: 100
     implemented: true
     stable: true
     requires_all: []
     requires_any: []
     conflicts: []
     recommends: []
     default: 0
     track_override: false
     in_catalog: true
     owner: ""
     category: ""
     user_selectable: true
   ```

2. Update `profiles:` in `config/features.yaml`, `FEATURES=()` in `scripts/test_all_combinations.sh`, and (if exposed in the web configurator) `docs/configurator/index.html`.

3. Regenerate the C++ headers and configurator/profile artifacts, then verify zero drift:
   ```bash
   python3 scripts/generate_feature_artifacts.py
   python3 scripts/check_feature_key_sync.py
   ```

4. Guard the feature code using the generated macro from `include/FeatureFlags.h`:
   ```cpp
   #if ENABLE_MY_FEATURE
   // Feature implementation
   #endif
   ```

---

## Related Documentation

- [README.md](../README.md) - Main project documentation
- [BUILD.md](../../BUILD.md) - Monorepo build wrapper and PlatformIO commands
- [configurator/README.md](configurator/README.md) - Local configurator dev, schema, and screen previews
- [USER_GUIDE.md](../USER_GUIDE.md) - User guide for operating CrossPoint
- [ForkDrift Configurator](https://unintendedsideeffects.github.io/ForkDrift-crosspointReader/configurator/) - Web-based configuration tool

---

**Questions or Issues?**

- Check [Troubleshooting](#troubleshooting) section above
- Open an issue on GitHub
- Consult the main [README.md](../README.md)

---

## Feature Store OTA Catalog

The Feature Store provides over-the-air firmware bundles with different feature configurations. The catalog is a JSON file hosted alongside release artifacts.

### Catalog Format

Each bundle entry contains:
- `id` — Unique bundle identifier (e.g., `latest-standard`)
- `displayName` — Human-readable name shown in the OTA picker UI
- `version` — Version tag or `latest`/`nightly`
- `board` — Target board (must match device, e.g., `esp32c3`)
- `featureFlags` — Comma-separated compile-time feature flags included in the bundle
- `downloadUrl` — Direct URL to the firmware binary
- `checksum` — SHA-256 of the binary (empty string if not yet computed)
- `binarySize` — Size in bytes (0 if not yet known)

### Compatibility Checks

Before offering a bundle for installation, the device checks:
1. **Board match** — `bundle.board` must equal the device's configured board
2. **Partition size** — `bundle.binarySize` (if non-zero) must fit in the OTA partition

Incompatible bundles are shown in the picker with a warning and cannot be selected.

### Catalog Location

The catalog JSON is stored at `docs/ota/feature-store-catalog.json` in the repository and served from the GitHub releases page at runtime.

---

## Appendix: Internal Build Macros

The following macros are internal build configuration parameters and not feature toggles:
- `ENABLE_ARDUINO_STRING`: Enables Arduino-compatible String optimizations in the helper libraries.
- `ENABLE_SERIAL_LOG`: Enables serial output logging for hardware debugging.
- `ENABLE_VISIBILITY`: Controls GCC symbol visibility flags for target builds.
- `ENABLE_GRAYSCALE`: Controls grayscale E-Ink display driver layout support.

---

**Last Updated:** 2026-05-29
