# Core/Feature API

This branch introduces a dedicated core-facing feature API to isolate platform
bootstrapping from compile-time feature wiring.

## Goals

- Keep core boot logic stable even when feature flags evolve.
- Expose one runtime catalog for feature observability (`/api/plugins`, logs).
- Validate feature dependencies in a single place.
- Centralize all runtime feature queries in `FeatureCatalog`.

## Components

- `src/core/features/FeatureCatalog.h/.cpp`
  - Owns the canonical runtime list of features.
  - Exposes lookup, enabled count, build string, JSON export.
  - Validates `requiresAll` and `requiresAny` dependency rules.
- `src/core/features/FeatureLifecycle.h/.cpp`
  - Provides explicit startup hook points for optional features.
  - Uses a registry table keyed by feature id (`kLifecycleHooks`) so startup
    work for each feature is declarative and does not require touching
    `main.cpp` or switch-style dispatch code.
  - `main.cpp` calls each stage once in order; each hook internally gates
    its work behind compile-time feature flags.
  - Stages: `onStorageReady`, `onSettingsLoaded`, `onFontSetup`.
- `src/core/CoreBootstrap.h/.cpp`
  - Initializes and validates the feature system from core setup.
  - Stores initialization status for future startup policies.
- `config/features.yaml`
  - Authoritative manifest for compile-time feature flags, `FeatureCatalog` metadata, and build profiles.
- `include/FeatureFlags.h`
  - Generated compile-time feature toggles (`ENABLE_*` macros) emitted by `scripts/generate_feature_artifacts.py`.
  - Used by `FeatureCatalog` descriptors and `#if` guards in Registration units.

## Startup Integration

`main.cpp` calls three lifecycle stages after the relevant system is ready:

```cpp
core::CoreBootstrap::initializeFeatureSystem(usbConnectedAtBoot);
// ... SD card init ...
core::FeatureLifecycle::onStorageReady();
// ... settings load ...
core::FeatureLifecycle::onSettingsLoaded(renderer);
// ... inside setupDisplayAndFonts(), after builtin fonts ...
core::FeatureLifecycle::onFontSetup(renderer);
```

Feature-specific `#if` blocks for startup (user fonts, dark mode, KOReader
credentials) live inside `FeatureLifecycle.cpp` rather than scattered
across `main.cpp`.

## Adding a Feature

1. Add the feature definition, default, dependencies (`requires_all` / `requires_any`), and catalog order entry in `config/features.yaml` (never hand-edit `include/FeatureFlags.h` or `src/core/features/FeatureCatalog.cpp`).
2. Run `python3 scripts/generate_feature_artifacts.py` to regenerate `include/FeatureFlags.h`, `src/core/features/FeatureCatalog.cpp`, `docs/configurator/features.generated.js`, and `config/profile-matrix.generated.json`.
3. Add startup behavior to the appropriate `FeatureLifecycle` hook.
4. Register the feature in `CoreBootstrap.cpp` (`registerFeature()` call).
5. Update tests in `test/host/test_feature_catalog.cpp` and run `python3 scripts/check_feature_key_sync.py`.
