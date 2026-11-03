# Modular Architecture Guide

## Overview

CrossPoint Reader now has a fully modular feature flag system that allows users to pick and choose exactly which features they want in their firmware. This document describes the architecture, testing strategy, and how to add new features.

## Architecture Principles

### 1. Feature Independence

Each feature is independently toggleable:
```cpp
#ifndef ENABLE_MARKDOWN
#define ENABLE_MARKDOWN 1
#endif

#if ENABLE_MARKDOWN
// Feature implementation
#endif
```

**Key principles:**
- `config/features.yaml` is the single source of truth; `include/FeatureFlags.h` and `src/core/features/FeatureCatalog.cpp` are generated from it via `python3 scripts/generate_feature_artifacts.py`
- Build profiles and `env:default` overrides in `platformio.ini` may differ from header defaults (for example hyphenation is off in `env:default`)
- Disabling a feature removes it entirely at compile-time (no runtime cost)
- Features have defined dependencies and conflicts
- Unimplemented features are prevented from being enabled

### 2. Dependency Management

Dependencies, defaults, and compile-time constraints are declared in `config/features.yaml` and validated by `scripts/feature_manifest.py`:

```yaml
features:
  markdown:
    macro: ENABLE_MARKDOWN
    label: Markdown/Obsidian
    description: Plain Markdown (.md) reader with frontmatter and callout rendering
    estimated_size_kib: 210
    implemented: true       # Is the code actually written?
    stable: true            # Is it production-ready?
    requires_all: []        # Must have these features enabled
    requires_any: []        # Must have at least one of these enabled
    conflicts: []           # Cannot coexist with these
    recommends: []          # Works best with these
    default: 1
    track_override: true
    in_catalog: true
```

The build system validates dependencies before generating configuration.

### 3. Graceful Degradation

When disabled features are accessed, the system shows user-friendly errors:

```cpp
#if ENABLE_MARKDOWN
  return loadMarkdown(path);
#else
  showFeatureDisabledError("Markdown support\nnot available\nin this build");
#endif
```

**Never crash or show cryptic errors when features are disabled.**

### 4. Runtime Observability

The core feature API (`core::FeatureCatalog`) provides runtime observability and
dependency validation.

```cpp
#include "core/features/FeatureCatalog.h"

if (core::FeatureCatalog::isEnabled("markdown")) {
  // Safe to use markdown-specific runtime paths
}

// Validate dependency graph at startup
String error;
bool ok = core::FeatureCatalog::validate(&error);

// Expose via web API (/api/plugins)
String json = core::FeatureCatalog::toJson();
```

### 5. Feature Startup Lifecycle

Feature-specific startup behavior (user fonts, dark mode, integration credential
stores) is centralized behind explicit lifecycle hooks rather than scattered as
`#if ENABLE_X` blocks in `main.cpp`.

```cpp
#include "core/features/FeatureLifecycle.h"

// After SD card mounted — features scan storage resources (font families, etc.)
core::FeatureLifecycle::onStorageReady();

// After settings loaded — features apply config to hardware/runtime state
core::FeatureLifecycle::onSettingsLoaded(renderer);

// During font setup — feature-provided font families are registered
core::FeatureLifecycle::onFontSetup(renderer);
```

`main.cpp` calls each stage once in order; each hook internally gates its work
behind compile-time feature flags so disabled features cost nothing.

Internally, `FeatureLifecycle` uses a registry table keyed by feature id,
making startup wiring additive (add one registry entry) instead of modifying
central boot flow logic.

**Adding startup behavior for a new feature:**

1. Add the feature's startup code inside the appropriate hook in
   `src/core/features/FeatureLifecycle.cpp`, guarded by `#if ENABLE_MY_FEATURE`.
2. No changes to `main.cpp` are required.

### 6. External Sleep App Hook

Sleep rendering has an extension point for future integrations (for example, TRMNL-like dashboards during sleep).

Implement this weak symbol in any compiled module:

```cpp
#include "activities/boot_sleep/SleepExtensionHooks.h"

namespace SleepExtensionHooks {
bool renderExternalSleepScreen(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  // Render your external sleep UI.
  // Return true when handled, false to fall back to built-in behavior.
  return false;
}
}  // namespace SleepExtensionHooks
```

Behavior:
- If implemented and returns `true`, `SleepActivity` skips built-in sleep rendering.
- If missing or returns `false`, standard CrossPoint sleep rendering is used.

## Current Features

| Feature | Flag | Size | Status | Dependencies |
|---------|------|------|--------|--------------|
| Bookerly Fonts | `ENABLE_BOOKERLY_FONTS` | ~1055KB | ✅ Stable | None |
| Noto Sans Fonts | `ENABLE_NOTOSANS_FONTS` | ~1009KB | ✅ Stable | None |
| Lexend Deca Fonts | `ENABLE_LEXENDDECA_FONTS` | ~824KB | ✅ Stable | None |
| Chare Ink Fonts | `ENABLE_CHAREINK_FONTS` | ~1029KB | ✅ Stable | None |
| Bitter Fonts | `ENABLE_BITTER_FONTS` | ~1177KB | ✅ Stable | None |
| OpenDyslexic Font Pack | `ENABLE_OPENDYSLEXIC_FONTS` | ~804KB | ✅ Stable | At least one full-charset font pack |
| PNG/JPEG Sleep | `ENABLE_IMAGE_SLEEP` | ~0KB | ✅ Stable | None |
| Book Images | `ENABLE_BOOK_IMAGES` | ~0KB | ✅ Stable | None |
| Markdown/Obsidian | `ENABLE_MARKDOWN` | ~191KB | ✅ Stable | None |
| Integrations Base | `ENABLE_INTEGRATIONS` | ~0KB | ✅ Stable | None |
| KOReader Sync | `ENABLE_KOREADER_SYNC` | ~0KB | ✅ Stable | `ENABLE_INTEGRATIONS` |
| OPDS Support | `ENABLE_CALIBRE_SYNC` | ~0KB | ✅ Stable | `ENABLE_INTEGRATIONS` |
| OPDS (BookLore) | `ENABLE_OPDS` | ~0KB | ✅ Stable | `ENABLE_CALIBRE_SYNC` |
| Background Server | `ENABLE_BACKGROUND_SERVER` | ~0KB | ✅ Stable | None |
| Pokemon Wallpaper Plugin | `ENABLE_POKEMON_WALLPAPER_PLUGIN` | ~16KB | ✅ Stable | `ENABLE_IMAGE_SLEEP` |
| Pokemon Party | `ENABLE_POKEMON_PARTY` | ~18KB | ✅ Stable | None |
| Focus Reading | `ENABLE_FOCUS_READING` | ~0KB | ✅ Stable | None |
| Guide Dots | `ENABLE_GUIDE_DOTS` | ~0KB | ✅ Stable | None |

Run `uv run python scripts/generate_build_config.py --list-features` for the complete catalog (EPUB, hyphenation, OTA, themes, clocks, etc.).

**Pokemon Party Behavior:**
The Pokemon Party feature transforms the "Recent Books" view into a persistent
6-slot party management screen. It calculates levels (based on floor(percent))
and evolution states directly from reading progress, persisting assignments in
`pokemon.json` sidecars within the book cache.

## Testing Strategy

### Automated Testing (CI)

**Feature Matrix Tests** (`.github/workflows/feature-matrix-test.yml`):
- Tests 11 critical combinations on every PR
- Validates firmware sizes
- Catches build failures early
- Runs in ~15 minutes

**Tested Combinations:**
1. All 3 profiles (lean, standard, full)
2. Each individual feature
3. Important combinations (e.g., "all except markdown")
4. Edge cases

**Nightly Tests:**
- Full 256-combination test (all possible feature sets)
- Size regression detection
- Non-linear interaction detection

### Manual Testing

Before release, test on physical hardware:
1. Lean profile - verify core functionality
2. Standard profile - verify common usage
3. Full profile - verify all features work together

### Size Validation

Run `scripts/measure_feature_sizes.py` monthly:
```bash
python scripts/measure_feature_sizes.py
```

This measures actual firmware sizes and detects:
- Size estimate drift
- Non-linear interactions between features
- Flash capacity violations

## Adding a New Feature

### Step 1: Implement the Feature

Create your feature code normally, without feature flags initially.

### Step 2: Declare the Feature in `config/features.yaml`

Do not hand-edit `include/FeatureFlags.h` or `src/core/features/FeatureCatalog.cpp` — both are generated from `config/features.yaml`. Add your feature under `features:` (and add its key to `compile.catalog_order` when `in_catalog: true`, plus any `compile.constraints` rules if needed):

```yaml
  my_feature:
    macro: ENABLE_MY_FEATURE
    label: My Feature Name
    description: Brief description of feature
    estimated_size_kib: 100
    implemented: true
    stable: true
    requires_all:
      - other_feature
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

### Step 3: Guard the Code

Wrap feature code with conditional compilation:

```cpp
#if ENABLE_MY_FEATURE
// Implementation
class MyFeature {
  // ...
};
#endif
```

Guard includes:
```cpp
#if ENABLE_MY_FEATURE
#include "MyFeature.h"
#endif
```

Guard instantiation:
```cpp
#if ENABLE_MY_FEATURE
  auto feature = std::make_unique<MyFeature>();
#else
  showFeatureDisabledError("MyFeature not available");
#endif
```

### Step 4: Regenerate Feature Artifacts

Run the artifact generator to update `include/FeatureFlags.h`, `src/core/features/FeatureCatalog.cpp`, `docs/configurator/features.generated.js`, and `config/profile-matrix.generated.json`:

```bash
python3 scripts/generate_feature_artifacts.py
python3 scripts/check_feature_key_sync.py
```

### Step 5: Verify Generated Feature Catalog

Confirm that `src/core/features/FeatureCatalog.cpp` and `include/FeatureFlags.h` were updated cleanly by `scripts/generate_feature_artifacts.py` and that `python3 scripts/generate_feature_artifacts.py --check` reports no drift.

### Step 6: Add Tests

Update `.github/workflows/feature-matrix-test.yml`:

```yaml
- name: "My Feature only"
  config: "--enable my_feature"
  expected_max_size_mb: 5.7
```

### Step 7: Measure Actual Size

```bash
python scripts/measure_feature_sizes.py
# Update size_kb in generate_build_config.py with actual measurement
```

### Step 8: Update Documentation

- Add to `docs/BUILD_CONFIGURATION.md` feature reference
- Update web UI (`docs/configurator/index.html`)
- Regenerate `docs/configurator/settings-schema.generated.js` with `scripts/generate_configurator_settings_schema.py`
- Document any user-facing changes

## Best Practices

### Do's ✅

- **Guard entire features** - If disabling, remove completely
- **Default to enabled** - Backward compatibility
- **Show user-friendly errors** - No crashes or cryptic messages
- **Validate dependencies** - Prevent invalid combinations
- **Measure actual sizes** - Don't guess
- **Test all combinations** - Use automated CI

### Don'ts ❌

- **Don't use runtime checks** - Compile-time only (except error messages)
- **Don't guess dependencies** - Declare them explicitly
- **Don't break default builds** - All flags default to 1
- **Don't expose unimplemented features** - Set `implemented=False`
- **Don't forget documentation** - Update all relevant docs

## Troubleshooting

### Build Fails with "undefined reference"

**Cause:** Feature code is referenced but not guarded.

**Fix:** Find the reference and wrap it:
```cpp
#if ENABLE_FEATURE
  useFeature();
#endif
```

### Configuration Validation Fails

**Cause:** Trying to enable unimplemented feature or violate dependencies.

**Fix:** Check error message:
```bash
python scripts/generate_build_config.py --enable my_feature
# ❌ Configuration errors:
#   • My Feature is not yet implemented...
```

### Firmware Size Exceeds Estimate

**Cause:** Size estimates are outdated or features interact non-linearly.

**Fix:** Re-measure sizes:
```bash
python scripts/measure_feature_sizes.py
# Update estimates in generate_build_config.py
```

### Feature Doesn't Work When Enabled

**Cause:** Missing initialization or incomplete guards.

**Debug:**
1. Check if feature is actually enabled:
   ```cpp
   Serial.printf("Feature enabled: %d\n", ENABLE_MY_FEATURE);
   ```
2. Verify no guards are missing
3. Check dependencies are also enabled

## CI/CD Integration

### On Every PR

- Feature matrix tests run automatically
- Validates 11 critical combinations
- Fails if any combination doesn't build
- Reports firmware sizes

### Nightly

- Full 256-combination test
- Size regression detection
- Results archived for trending

### On Release

- Manually test lean, standard, full on hardware
- Run `measure_feature_sizes.py` to update estimates
- Update documentation if features changed

## Performance Considerations

### Compile Time

- Full build: ~5 minutes
- Custom build: ~5 minutes (same)
- Configuration generation: <1 second

**Feature flags have zero compile-time overhead** - same build time regardless of which features enabled.

### Flash Size

- Lean: ~2.4MB (all optional flags off)
- Standard: ~5.6MB (recommended)
- Full: ~5.6MB (CrossInk fonts + Markdown/integrations/plugins)

**Feature flags enable significant flash savings** for users who don't need all features.

### Runtime Performance

- Feature detection: zero cost (constexpr)
- Disabled code: completely removed (zero cost)
- Error messages: only when accessing disabled features

**Feature flags have zero runtime overhead** - no performance difference vs always-on code.

## Future Enhancements

### Planned Features

- Advanced hyphenation (toggleable)
- Experimental formats (toggleable)
- Custom font pipeline in web picker (user uploads TTF/OTF, conversion runs locally, generated bitmap pack is baked into custom build) - roadmap only, pending value/performance tradeoff review

### System Improvements

- Pre-built firmware assets (common configs as release artifacts)
- Web service for one-click builds
- Feature usage telemetry
- A/B firmware partitions for safe rollback

## References

- **Fork & Branch Strategy:** [fork-strategy.md](fork-strategy.md)
- **Build Configuration:** `docs/BUILD_CONFIGURATION.md`

## Questions?

- Check troubleshooting section above
- Review test failures in CI logs
- Open an issue on GitHub
- Consult main README.md

---

**Last Updated:** 2026-05-29
**Status:** Production-Ready (P0+P1 items complete)
**Next Review:** Monthly (measure sizes, update docs)
