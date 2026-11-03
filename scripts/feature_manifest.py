#!/usr/bin/env python3
"""
Feature manifest loader and validator for CrossPoint Reader.

Loads config/features.yaml and provides manifest validation, feature resolution,
profile calculation, and C++ compile/catalog projection metadata.
"""

import re
from dataclasses import dataclass, field
from pathlib import Path
from types import MappingProxyType
from typing import Any, Dict, List, Mapping, Optional, Set, Tuple

import yaml

ROOT = Path(__file__).parent.parent
MANIFEST_PATH = ROOT / "config" / "features.yaml"

CONSTRAINT_TYPES = (
    "error_if_override",
    "force_off",
    "force_value",
    "derived_ifndef",
)
MACRO_NAME_RE = re.compile(r"^ENABLE_[A-Z][A-Z0-9_]*$")
IDENTIFIER_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
ENABLED_MACRO_RE = re.compile(r"^(ENABLE_[A-Z][A-Z0-9_]*) != 0$")
ENABLED_LITERALS = {"true", "false"}
FEATURE_RECORD_KEYS = frozenset(
    {
        "macro",
        "label",
        "description",
        "estimated_size_kib",
        "implemented",
        "stable",
        "requires_all",
        "requires_any",
        "conflicts",
        "recommends",
        "default",
        "track_override",
        "in_catalog",
        "catalog_label",
        "catalog_enabled",
        "catalog_requires_all",
        "catalog_requires_any",
        "catalog_empty_requires_all_array",
        "catalog_requires_all_symbol",
        "catalog_requires_any_symbol",
        "default_comment",
        "owner",
        "category",
        "user_selectable",
    }
)
COMPILE_KEYS = frozenset(
    {
        "catalog_order",
        "override_order",
        "defaults_order",
        "catalog_arrays_order",
        "catalog_only",
        "extra_macros",
        "sleep_image_allowed_exts",
        "constraints",
    }
)
CATALOG_ONLY_KEYS = frozenset(
    {
        "macro",
        "label",
        "default",
        "track_override",
        "catalog_enabled",
        "enabled",
        "catalog_requires_all",
        "requires_all",
        "catalog_requires_any",
        "requires_any",
        "catalog_empty_requires_all_array",
        "catalog_requires_all_symbol",
        "catalog_requires_any_symbol",
        "default_comment",
        "owner",
        "category",
        "user_selectable",
    }
)
EXTRA_MACRO_KEYS = frozenset({"default", "track_override", "default_comment"})
SLEEP_EXTS_KEYS = frozenset({"enabled_macro", "when_enabled", "when_disabled", "comment"})
CONSTRAINT_KEYS = {
    "error_if_override": frozenset({"type", "macro", "message", "unless_all", "unless_any", "comment"}),
    "force_off": frozenset({"type", "macros", "unless_all", "unless_any", "comment"}),
    "force_value": frozenset({"type", "macro", "when", "then", "else", "comment"}),
    "derived_ifndef": frozenset({"type", "macro", "when_any", "comment"}),
}


def _pascal_case(key: str) -> str:
    return "".join(part.capitalize() for part in key.split("_") if part)


@dataclass(frozen=True)
class FeatureRecord:
    key: str
    macro: str
    label: str
    description: str
    estimated_size_kib: int
    implemented: bool
    stable: bool
    requires_all: Tuple[str, ...] = ()
    requires_any: Tuple[str, ...] = ()
    conflicts: Tuple[str, ...] = ()
    recommends: Tuple[str, ...] = ()
    default: Optional[int] = None
    track_override: bool = False
    in_catalog: bool = True
    catalog_label: Optional[str] = None
    catalog_enabled: Optional[str] = None
    catalog_requires_all: Optional[Tuple[str, ...]] = None
    catalog_requires_any: Optional[Tuple[str, ...]] = None
    catalog_empty_requires_all_array: bool = False
    catalog_requires_all_symbol: Optional[str] = None
    catalog_requires_any_symbol: Optional[str] = None
    default_comment: Optional[str] = None
    owner: str = ""
    category: str = ""
    user_selectable: bool = True


@dataclass(frozen=True)
class CatalogEntry:
    key: str
    label: str
    enabled: str
    requires_all: Tuple[str, ...]
    requires_any: Tuple[str, ...]
    empty_requires_all_array: bool
    owner: str
    category: str
    user_selectable: bool
    requires_all_symbol: Optional[str] = None
    requires_any_symbol: Optional[str] = None

    def resolved_requires_all_symbol(self) -> Optional[str]:
        if self.requires_all or self.empty_requires_all_array:
            return self.requires_all_symbol or f"kRequires{_pascal_case(self.key)}All"
        return None

    def resolved_requires_any_symbol(self) -> Optional[str]:
        if self.requires_any:
            return self.requires_any_symbol or f"kRequires{_pascal_case(self.key)}Any"
        return None

    def to_dict(self) -> Dict[str, Any]:
        return {
            "key": self.key,
            "label": self.label,
            "enabled": self.enabled,
            "requires_all": list(self.requires_all),
            "requires_any": list(self.requires_any),
            "empty_requires_all_array": self.empty_requires_all_array,
            "owner": self.owner,
            "category": self.category,
            "user_selectable": self.user_selectable,
        }


@dataclass(frozen=True)
class CatalogOnlyRecord:
    macro: str
    default: Optional[int]
    track_override: bool
    entry: CatalogEntry
    default_comment: Optional[str] = None


@dataclass(frozen=True)
class ExtraMacro:
    macro: str
    default: int
    track_override: bool
    default_comment: Optional[str] = None


@dataclass(frozen=True)
class ConstraintRule:
    rule_type: str
    macro: Optional[str] = None
    macros: Tuple[str, ...] = ()
    message: Optional[str] = None
    unless_all: Tuple[str, ...] = ()
    unless_any: Tuple[str, ...] = ()
    when: Optional[str] = None
    when_any: Tuple[str, ...] = ()
    then_value: Optional[int] = None
    else_value: Optional[int] = None
    comment: Optional[str] = None

    def to_dict(self) -> Dict[str, Any]:
        result: Dict[str, Any] = {
            "type": self.rule_type,
            "macro": self.macro,
            "macros": list(self.macros),
            "message": self.message,
            "unless_all": list(self.unless_all),
            "unless_any": list(self.unless_any),
            "when": self.when,
            "when_any": list(self.when_any),
            "then": self.then_value,
            "else": self.else_value,
        }
        if self.comment is not None:
            result["comment"] = self.comment
        return result


@dataclass(frozen=True)
class SleepImageExts:
    enabled_macro: str
    when_enabled: Tuple[str, ...]
    when_disabled: Tuple[str, ...]
    comment: Optional[str] = None

    def to_dict(self) -> Dict[str, Any]:
        result: Dict[str, Any] = {
            "enabled_macro": self.enabled_macro,
            "when_enabled": list(self.when_enabled),
            "when_disabled": list(self.when_disabled),
        }
        if self.comment is not None:
            result["comment"] = self.comment
        return result


@dataclass(frozen=True)
class CompileSpec:
    catalog_order: Tuple[str, ...]
    catalog_only: Mapping[str, CatalogOnlyRecord]
    extra_macros: Mapping[str, ExtraMacro]
    constraints: Tuple[ConstraintRule, ...]
    sleep_image_allowed_exts: SleepImageExts
    override_order: Tuple[str, ...] = ()
    defaults_order: Tuple[str, ...] = ()
    catalog_arrays_order: Tuple[str, ...] = ()


@dataclass(frozen=True)
class ProfileRecord:
    name: str
    description: str
    extends: Optional[str] = None
    features: Mapping[str, bool] = field(default_factory=dict)


class FeatureManifest:
    def __init__(self, manifest_dict: Dict[str, Any]):
        self._raw = manifest_dict
        self.schema_version = manifest_dict.get("schema_version") if isinstance(manifest_dict, dict) else None
        self._features: Dict[str, FeatureRecord] = {}
        self._profiles: Dict[str, ProfileRecord] = {}
        self.compile: Optional[CompileSpec] = None

        self._parse_and_validate()

    @property
    def features(self) -> Mapping[str, FeatureRecord]:
        return MappingProxyType(self._features)

    @property
    def profiles(self) -> Mapping[str, ProfileRecord]:
        return MappingProxyType(self._profiles)

    def catalog_entries(self) -> Tuple[CatalogEntry, ...]:
        if self.compile is None:
            raise ValueError("Manifest missing compile section")
        entries: Dict[str, CatalogEntry] = {}
        for key, feat in self._features.items():
            if feat.in_catalog:
                entries[key] = _catalog_entry_from_feature(feat)
        for key, record in self.compile.catalog_only.items():
            entries[key] = record.entry
        ordered: List[CatalogEntry] = []
        for key in self.compile.catalog_order:
            if key not in entries:
                raise ValueError(f"compile.catalog_order references unknown catalog key {key}")
            ordered.append(entries[key])
        return tuple(ordered)

    def catalog_dependency_arrays(self) -> Tuple[Tuple[str, Tuple[str, ...]], ...]:
        if self.compile is None:
            raise ValueError("Manifest missing compile section")
        arrays_by_symbol: Dict[str, Tuple[str, ...]] = {}
        discovery_order: List[str] = []

        def register(symbol: Optional[str], values: Tuple[str, ...]) -> None:
            if symbol is None:
                return
            if symbol in arrays_by_symbol:
                if arrays_by_symbol[symbol] != values:
                    raise ValueError(
                        f"Catalog dependency symbol {symbol} has conflicting values: "
                        f"{arrays_by_symbol[symbol]} vs {values}"
                    )
                return
            arrays_by_symbol[symbol] = values
            discovery_order.append(symbol)

        for entry in self.catalog_entries():
            register(entry.resolved_requires_all_symbol(), entry.requires_all)
            register(entry.resolved_requires_any_symbol(), entry.requires_any)

        ordered: List[Tuple[str, Tuple[str, ...]]] = []
        seen: Set[str] = set()
        for symbol in self.compile.catalog_arrays_order:
            if symbol in arrays_by_symbol and symbol not in seen:
                seen.add(symbol)
                ordered.append((symbol, arrays_by_symbol[symbol]))
        for symbol in discovery_order:
            if symbol not in seen:
                seen.add(symbol)
                ordered.append((symbol, arrays_by_symbol[symbol]))
        return tuple(ordered)

    def macro_defaults(self) -> Tuple[Tuple[str, int], ...]:
        if self.compile is None:
            raise ValueError("Manifest missing compile section")
        by_macro: Dict[str, int] = {}

        def record_default(macro: str, value: int) -> None:
            if macro in by_macro:
                raise ValueError(f"Duplicate compile default for {macro}")
            by_macro[macro] = value

        for key in self.compile.catalog_order:
            feat = self._features.get(key)
            if feat is not None and feat.default is not None:
                record_default(feat.macro, feat.default)
            only = self.compile.catalog_only.get(key)
            if only is not None and only.default is not None:
                record_default(only.macro, only.default)
        leftovers = [
            feat
            for feat in self._features.values()
            if feat.default is not None and feat.macro not in by_macro
        ]
        for feat in sorted(leftovers, key=lambda item: item.key):
            assert feat.default is not None
            record_default(feat.macro, feat.default)
        for extra in sorted(self.compile.extra_macros.values(), key=lambda item: item.macro):
            record_default(extra.macro, extra.default)

        defaults: List[Tuple[str, int]] = []
        seen: Set[str] = set()
        for macro in self.compile.defaults_order:
            if macro in by_macro and macro not in seen:
                seen.add(macro)
                defaults.append((macro, by_macro[macro]))
        for macro, value in by_macro.items():
            if macro not in seen:
                seen.add(macro)
                defaults.append((macro, value))
        return tuple(defaults)

    def macro_default_comments(self) -> Mapping[str, str]:
        if self.compile is None:
            raise ValueError("Manifest missing compile section")
        comments: Dict[str, str] = {}
        for feat in self._features.values():
            if feat.default_comment:
                comments[feat.macro] = feat.default_comment
        for only in self.compile.catalog_only.values():
            if only.default_comment:
                comments[only.macro] = only.default_comment
        for extra in self.compile.extra_macros.values():
            if extra.default_comment:
                comments[extra.macro] = extra.default_comment
        return MappingProxyType(comments)

    def override_macros(self) -> Tuple[str, ...]:
        if self.compile is None:
            raise ValueError("Manifest missing compile section")
        canonical: List[str] = []
        tracked: Set[str] = set()

        def add_tracked(macro: str) -> None:
            if macro in tracked:
                return
            tracked.add(macro)
            canonical.append(macro)

        for key in self.compile.catalog_order:
            feat = self._features.get(key)
            if feat is not None and feat.track_override:
                add_tracked(feat.macro)
        leftovers = [
            feat
            for feat in self._features.values()
            if feat.track_override and feat.macro not in tracked
        ]
        for feat in sorted(leftovers, key=lambda item: item.key):
            add_tracked(feat.macro)
        for key in self.compile.catalog_order:
            only = self.compile.catalog_only.get(key)
            if only is not None and only.track_override:
                add_tracked(only.macro)
        for extra in sorted(self.compile.extra_macros.values(), key=lambda item: item.macro):
            if extra.track_override:
                add_tracked(extra.macro)

        ordered: List[str] = []
        seen: Set[str] = set()
        for macro in self.compile.override_order:
            if macro in tracked and macro not in seen:
                seen.add(macro)
                ordered.append(macro)
        for macro in canonical:
            if macro not in seen:
                seen.add(macro)
                ordered.append(macro)
        return tuple(ordered)

    def _parse_and_validate(self):
        if not isinstance(self._raw, dict):
            raise ValueError("Manifest root must be a mapping")

        if self.schema_version != 1:
            raise ValueError(f"Unsupported schema_version: {self.schema_version}")

        # Parse features
        if "features" not in self._raw or not isinstance(self._raw["features"], dict):
            raise ValueError("Manifest missing features mapping")
        raw_features = self._raw["features"]
        macros_seen: Set[str] = set()

        for key, data in raw_features.items():
            if not isinstance(data, dict):
                raise ValueError(f"Feature {key} must be a mapping")
            if key in self._features:
                raise ValueError(f"Duplicate feature key: {key}")
            _require_identifier(key, f"Feature key {key}")
            _reject_unknown_keys(data, FEATURE_RECORD_KEYS, f"Feature {key}")

            macro = data.get("macro")
            if not isinstance(macro, str) or not macro:
                raise ValueError(f"Feature {key} missing or empty macro string")
            _require_macro_name(macro, f"Feature {key} macro")
            if macro in macros_seen:
                raise ValueError(f"Duplicate macro {macro} in feature {key}")
            macros_seen.add(macro)

            label = data.get("label")
            if not isinstance(label, str) or not label:
                raise ValueError(f"Feature {key} missing or empty label string")

            description = data.get("description")
            if not isinstance(description, str) or not description:
                raise ValueError(f"Feature {key} missing or empty description string")

            implemented = data.get("implemented")
            if not isinstance(implemented, bool):
                raise ValueError(f"Feature {key} missing or non-boolean implemented field")

            stable = data.get("stable")
            if not isinstance(stable, bool):
                raise ValueError(f"Feature {key} missing or non-boolean stable field")

            estimated_size_kib = data.get("estimated_size_kib")
            if not isinstance(estimated_size_kib, int) or type(estimated_size_kib) is bool or estimated_size_kib < 0:
                raise ValueError(f"Feature {key} missing or invalid non-negative integer estimated_size_kib")

            def check_list_str(field_name: str) -> Tuple[str, ...]:
                val = data.get(field_name)
                if not isinstance(val, list) or not all(isinstance(x, str) for x in val):
                    raise ValueError(f"Feature {key} field {field_name} must be a list of strings")
                return tuple(val)

            requires_all = check_list_str("requires_all")
            requires_any = check_list_str("requires_any")
            conflicts = check_list_str("conflicts")
            recommends = check_list_str("recommends")

            default = _optional_bit(data, "default", key)
            track_override = _optional_bool(data, "track_override", key, False)
            in_catalog = _optional_bool(data, "in_catalog", key, True)
            catalog_label = _optional_str(data, "catalog_label", key)
            catalog_enabled = _optional_str(data, "catalog_enabled", key)
            catalog_requires_all = _optional_str_tuple(data, "catalog_requires_all", key)
            catalog_requires_any = _optional_str_tuple(data, "catalog_requires_any", key)
            catalog_empty_requires_all_array = _optional_bool(
                data, "catalog_empty_requires_all_array", key, False
            )
            catalog_requires_all_symbol = _optional_str(data, "catalog_requires_all_symbol", key)
            catalog_requires_any_symbol = _optional_str(data, "catalog_requires_any_symbol", key)
            if catalog_requires_all_symbol is not None:
                _require_identifier(catalog_requires_all_symbol, f"Feature {key} catalog_requires_all_symbol")
            if catalog_requires_any_symbol is not None:
                _require_identifier(catalog_requires_any_symbol, f"Feature {key} catalog_requires_any_symbol")
            default_comment = _optional_str(data, "default_comment", key)
            owner = _optional_str(data, "owner", key) or ""
            category = _optional_str(data, "category", key) or ""
            user_selectable = _optional_bool(data, "user_selectable", key, True)
            if catalog_empty_requires_all_array:
                resolved_all = (
                    catalog_requires_all if catalog_requires_all is not None else requires_all
                )
                if resolved_all:
                    raise ValueError(
                        f"Feature {key} catalog_empty_requires_all_array requires empty catalog requires_all"
                    )

            feat = FeatureRecord(
                key=key,
                macro=macro,
                label=label,
                description=description,
                estimated_size_kib=estimated_size_kib,
                implemented=implemented,
                stable=stable,
                requires_all=requires_all,
                requires_any=requires_any,
                conflicts=conflicts,
                recommends=recommends,
                default=default,
                track_override=track_override,
                in_catalog=in_catalog,
                catalog_label=catalog_label,
                catalog_enabled=catalog_enabled,
                catalog_requires_all=catalog_requires_all,
                catalog_requires_any=catalog_requires_any,
                catalog_empty_requires_all_array=catalog_empty_requires_all_array,
                catalog_requires_all_symbol=catalog_requires_all_symbol,
                catalog_requires_any_symbol=catalog_requires_any_symbol,
                default_comment=default_comment,
                owner=owner,
                category=category,
                user_selectable=user_selectable,
            )
            self._features[key] = feat

        # Validate feature dependencies and references
        for key, feat in self._features.items():
            for req in feat.requires_all:
                if req not in self._features:
                    raise ValueError(f"Feature {key} requires unknown feature {req}")
                if req == key:
                    raise ValueError(f"Feature {key} requires itself")
            for req in feat.requires_any:
                if req not in self._features:
                    raise ValueError(f"Feature {key} requires_any unknown feature {req}")
                if req == key:
                    raise ValueError(f"Feature {key} requires_any itself")
            for conf in feat.conflicts:
                if conf not in self._features:
                    raise ValueError(f"Feature {key} conflicts with unknown feature {conf}")
                if conf == key:
                    raise ValueError(f"Feature {key} conflicts with itself")
            for rec in feat.recommends:
                if rec not in self._features:
                    raise ValueError(f"Feature {key} recommends unknown feature {rec}")

        # Cycle detection on requires_all graph using 3-color (White/Gray/Black) DFS
        WHITE, GRAY, BLACK = 0, 1, 2
        color: Dict[str, int] = {k: WHITE for k in self._features}

        def dfs(u: str):
            color[u] = GRAY
            for v in self._features[u].requires_all:
                if color[v] == GRAY:
                    raise ValueError(f"Dependency cycle detected involving feature {v}")
                elif color[v] == WHITE:
                    dfs(v)
            color[u] = BLACK

        for k in self._features:
            if color[k] == WHITE:
                dfs(k)

        # Parse profiles
        if "profiles" not in self._raw or not isinstance(self._raw["profiles"], dict):
            raise ValueError("Manifest missing profiles mapping")
        raw_profiles = self._raw["profiles"]

        for pname, pdata in raw_profiles.items():
            if not isinstance(pdata, dict):
                raise ValueError(f"Profile {pname} must be a mapping")

            description = pdata.get("description")
            if not isinstance(description, str) or not description:
                raise ValueError(f"Profile {pname} missing or empty description string")

            extends = pdata.get("extends")
            if extends is not None and not isinstance(extends, str):
                raise ValueError(f"Profile {pname} extends field must be a string or None")

            p_feats = pdata.get("features")
            if not isinstance(p_feats, dict):
                raise ValueError(f"Profile {pname} missing features mapping")

            for fk, fval in p_feats.items():
                if not isinstance(fk, str) or fk not in self._features:
                    raise ValueError(f"Profile {pname} references unknown feature {fk}")
                if not isinstance(fval, bool):
                    raise ValueError(f"Profile {pname} feature {fk} value must be a boolean")

            prof = ProfileRecord(
                name=pname,
                description=description,
                extends=extends,
                features=MappingProxyType(dict(p_feats)),
            )
            self._profiles[pname] = prof

        # Validate profile inheritance cycles
        for pname, prof in self._profiles.items():
            visited = set()
            curr = prof.extends
            while curr:
                if curr in visited or curr == pname:
                    raise ValueError(f"Profile inheritance cycle detected in profile {pname}")
                visited.add(curr)
                if curr not in self._profiles:
                    raise ValueError(f"Profile {pname} extends unknown profile {curr}")
                curr = self._profiles[curr].extends

        if "compile" in self._raw:
            self.compile = _parse_compile_spec(self._raw["compile"])
            self._validate_compile_spec()

    def _validate_compile_spec(self) -> None:
        assert self.compile is not None
        catalog_keys = {key for key, feat in self._features.items() if feat.in_catalog}
        catalog_keys.update(self.compile.catalog_only.keys())
        order = self.compile.catalog_order
        if len(order) != len(set(order)):
            raise ValueError("compile.catalog_order contains duplicate keys")
        for key in order:
            _require_identifier(key, f"compile.catalog_order key {key}")
        if set(order) != catalog_keys:
            missing = catalog_keys - set(order)
            extra = set(order) - catalog_keys
            raise ValueError(
                f"compile.catalog_order does not match catalog keys missing={sorted(missing)} extra={sorted(extra)}"
            )
        feature_macros = {feat.macro for feat in self._features.values()}
        for key, only in self.compile.catalog_only.items():
            if key in self._features:
                raise ValueError(f"compile.catalog_only {key} duplicates a configurator feature")
            if only.macro in feature_macros:
                raise ValueError(f"compile.catalog_only {key} reuses feature macro {only.macro}")
        for extra in self.compile.extra_macros.values():
            if extra.macro in feature_macros:
                raise ValueError(f"compile.extra_macros reuses feature macro {extra.macro}")
            if any(extra.macro == only.macro for only in self.compile.catalog_only.values()):
                raise ValueError(f"compile.extra_macros reuses catalog-only macro {extra.macro}")
        catalog_key_set = set(order)
        for entry in self.catalog_entries():
            for dep in entry.requires_all + entry.requires_any:
                if dep not in catalog_key_set:
                    raise ValueError(f"Catalog {entry.key} depends on non-catalog key {dep}")
        self.catalog_dependency_arrays()
        self._validate_known_macros()
        self._validate_error_override_tracking()

    def known_input_macros(self) -> Set[str]:
        macros = {feat.macro for feat in self._features.values()}
        if self.compile is None:
            return macros
        for only in self.compile.catalog_only.values():
            macros.add(only.macro)
        for extra in self.compile.extra_macros.values():
            macros.add(extra.macro)
        return macros

    def _validate_known_macros(self) -> None:
        assert self.compile is not None
        known = self.known_input_macros()
        enabled_macro = self.compile.sleep_image_allowed_exts.enabled_macro
        if enabled_macro not in known:
            raise ValueError(f"compile.sleep_image_allowed_exts enabled_macro {enabled_macro} is unknown")
        for entry in self.catalog_entries():
            _require_enabled_expression(entry.enabled, entry.key, known)
        for index, rule in enumerate(self.compile.constraints):
            label = f"compile.constraints[{index}]"
            defined = rule.rule_type == "derived_ifndef"
            for macro in _constraint_reference_macros(rule):
                if macro not in known:
                    raise ValueError(f"{label} references unknown macro {macro}")
            if rule.macro and not defined and rule.macro not in known:
                raise ValueError(f"{label} references unknown macro {rule.macro}")
            if rule.macro and defined and not MACRO_NAME_RE.match(rule.macro):
                raise ValueError(f"{label} derived macro {rule.macro} is not a valid ENABLE_* name")
            for macro in _constraint_reference_macros(rule):
                _require_macro_name(macro, f"{label} macro")
            if rule.macro:
                _require_macro_name(rule.macro, f"{label} macro")

    def _macro_tracks_override(self, macro: str) -> bool:
        assert self.compile is not None
        for feat in self._features.values():
            if feat.macro == macro:
                return feat.track_override
        for only in self.compile.catalog_only.values():
            if only.macro == macro:
                return only.track_override
        for extra in self.compile.extra_macros.values():
            if extra.macro == macro:
                return extra.track_override
        return False

    def _validate_error_override_tracking(self) -> None:
        assert self.compile is not None
        for index, rule in enumerate(self.compile.constraints):
            if rule.rule_type != "error_if_override" or not rule.macro:
                continue
            if not self._macro_tracks_override(rule.macro):
                raise ValueError(
                    f"compile.constraints[{index}] error_if_override target {rule.macro} "
                    "must set track_override so FEATURE_OVERRIDE_* exists"
                )

    def resolve_profile(self, name: str) -> Dict[str, bool]:
        if name not in self._profiles:
            raise ValueError(f"Unknown profile: {name}")

        profile_chain = []
        curr: Optional[str] = name
        while curr:
            profile_chain.append(self._profiles[curr])
            curr = self._profiles[curr].extends

        # Merge features from base down to leaf
        base_overrides: Dict[str, bool] = {}
        for p in reversed(profile_chain):
            base_overrides.update(p.features)

        return self.resolve_features(base_overrides)

    def resolve_features(self, overrides: Optional[Dict[str, bool]] = None) -> Dict[str, bool]:
        resolved: Dict[str, bool] = {key: False for key in self._features}
        if overrides:
            for k, v in overrides.items():
                if k not in self._features:
                    raise ValueError(f"Unknown feature override: {k}")
                if not isinstance(v, bool):
                    raise ValueError(f"Feature override {k} must be a boolean")
                resolved[k] = v

        # Deterministically close requires_all dependencies
        changed = True
        while changed:
            changed = False
            for k, enabled in list(resolved.items()):
                if not enabled:
                    continue
                feat = self._features[k]
                for req in feat.requires_all:
                    if not resolved.get(req, False):
                        resolved[req] = True
                        changed = True

        # Validate requires_any semantics
        for k, enabled in resolved.items():
            if not enabled:
                continue
            feat = self._features[k]
            if feat.requires_any:
                if not any(resolved.get(r, False) for r in feat.requires_any):
                    raise ValueError(f"Feature {k} requires at least one of: {list(feat.requires_any)}")

        # Validate conflict semantics
        for k, enabled in resolved.items():
            if not enabled:
                continue
            feat = self._features[k]
            for conf in feat.conflicts:
                if resolved.get(conf, False):
                    raise ValueError(f"Feature {k} conflicts with {conf}")

        return resolved


def _reject_unknown_keys(data: Dict[str, Any], allowed: Set[str], label: str) -> None:
    unknown = sorted(set(data) - allowed)
    if unknown:
        raise ValueError(f"{label} has unknown properties: {', '.join(unknown)}")


def _require_identifier(value: str, label: str) -> None:
    if not IDENTIFIER_RE.fullmatch(value):
        raise ValueError(f"{label} is not a safe generated C++ identifier")


def _require_macro_name(value: str, label: str) -> None:
    if not MACRO_NAME_RE.fullmatch(value):
        raise ValueError(f"{label} {value} is not a valid ENABLE_* name")


def _optional_bit(data: Dict[str, Any], field_name: str, key: str) -> Optional[int]:
    if field_name not in data:
        return None
    value = data[field_name]
    if value not in (0, 1) or type(value) is bool:
        raise ValueError(f"Feature {key} field {field_name} must be 0 or 1")
    return int(value)


def _optional_bool(data: Dict[str, Any], field_name: str, key: str, default: bool) -> bool:
    if field_name not in data:
        return default
    value = data[field_name]
    if not isinstance(value, bool):
        raise ValueError(f"Feature {key} field {field_name} must be a boolean")
    return value


def _optional_str(data: Dict[str, Any], field_name: str, key: str) -> Optional[str]:
    if field_name not in data:
        return None
    value = data[field_name]
    if not isinstance(value, str):
        raise ValueError(f"Feature {key} field {field_name} must be a string")
    return value


def _optional_str_tuple(data: Dict[str, Any], field_name: str, key: str) -> Optional[Tuple[str, ...]]:
    if field_name not in data:
        return None
    value = data[field_name]
    if not isinstance(value, list) or not all(isinstance(item, str) for item in value):
        raise ValueError(f"Feature {key} field {field_name} must be a list of strings")
    return tuple(value)


def _required_str_tuple(data: Dict[str, Any], field_name: str, label: str) -> Tuple[str, ...]:
    value = data.get(field_name)
    if not isinstance(value, list) or not all(isinstance(item, str) for item in value):
        raise ValueError(f"{label} field {field_name} must be a list of strings")
    return tuple(value)


def _require_enabled_expression(expression: str, key: str, known: Set[str]) -> None:
    if expression in ENABLED_LITERALS:
        return
    match = ENABLED_MACRO_RE.fullmatch(expression)
    if match is None:
        raise ValueError(
            f"Catalog {key} enabled expression must be true, false, or KNOWN_MACRO != 0"
        )
    macro = match.group(1)
    if macro not in known:
        raise ValueError(f"Catalog {key} enabled expression references unknown macro {macro}")


def _constraint_reference_macros(rule: ConstraintRule) -> Tuple[str, ...]:
    refs: List[str] = []
    refs.extend(rule.unless_all)
    refs.extend(rule.unless_any)
    refs.extend(rule.when_any)
    refs.extend(rule.macros)
    if rule.when:
        refs.append(rule.when)
    if rule.rule_type != "derived_ifndef" and rule.macro:
        refs.append(rule.macro)
    return tuple(refs)


def _catalog_entry_from_feature(feat: FeatureRecord) -> CatalogEntry:
    requires_all = feat.catalog_requires_all if feat.catalog_requires_all is not None else feat.requires_all
    requires_any = feat.catalog_requires_any if feat.catalog_requires_any is not None else feat.requires_any
    return CatalogEntry(
        key=feat.key,
        label=feat.catalog_label if feat.catalog_label is not None else feat.label,
        enabled=feat.catalog_enabled if feat.catalog_enabled is not None else f"{feat.macro} != 0",
        requires_all=requires_all,
        requires_any=requires_any,
        empty_requires_all_array=feat.catalog_empty_requires_all_array,
        owner=feat.owner,
        category=feat.category,
        user_selectable=feat.user_selectable,
        requires_all_symbol=feat.catalog_requires_all_symbol,
        requires_any_symbol=feat.catalog_requires_any_symbol,
    )


def _parse_catalog_entry(key: str, data: Dict[str, Any]) -> CatalogEntry:
    label = data.get("label")
    if not isinstance(label, str) or not label:
        raise ValueError(f"compile catalog {key} missing or empty label")
    enabled = data.get("catalog_enabled", data.get("enabled"))
    if not isinstance(enabled, str) or not enabled:
        raise ValueError(f"compile catalog {key} missing enabled expression")
    requires_all = (
        _required_str_tuple(data, "catalog_requires_all", f"compile catalog {key}")
        if "catalog_requires_all" in data
        else _required_str_tuple(data, "requires_all", f"compile catalog {key}")
        if "requires_all" in data
        else ()
    )
    requires_any = (
        _required_str_tuple(data, "catalog_requires_any", f"compile catalog {key}")
        if "catalog_requires_any" in data
        else _required_str_tuple(data, "requires_any", f"compile catalog {key}")
        if "requires_any" in data
        else ()
    )
    empty = data.get("catalog_empty_requires_all_array", False)
    if not isinstance(empty, bool):
        raise ValueError(f"compile catalog {key} catalog_empty_requires_all_array must be a boolean")
    if empty and requires_all:
        raise ValueError(f"compile catalog {key} empty requires_all array must be empty")
    all_symbol = _optional_str(data, "catalog_requires_all_symbol", key)
    any_symbol = _optional_str(data, "catalog_requires_any_symbol", key)
    if all_symbol is not None:
        _require_identifier(all_symbol, f"compile catalog {key} catalog_requires_all_symbol")
    if any_symbol is not None:
        _require_identifier(any_symbol, f"compile catalog {key} catalog_requires_any_symbol")
    owner = data.get("owner", "")
    category = data.get("category", "")
    user_selectable = data.get("user_selectable", True)
    if not isinstance(owner, str) or not isinstance(category, str) or not isinstance(user_selectable, bool):
        raise ValueError(f"compile catalog {key} owner/category/user_selectable are invalid")
    return CatalogEntry(
        key=key,
        label=label,
        enabled=enabled,
        requires_all=requires_all,
        requires_any=requires_any,
        empty_requires_all_array=empty,
        owner=owner,
        category=category,
        user_selectable=user_selectable,
        requires_all_symbol=all_symbol,
        requires_any_symbol=any_symbol,
    )


def _parse_constraint(index: int, data: Any) -> ConstraintRule:
    label = f"compile.constraints[{index}]"
    if not isinstance(data, dict):
        raise ValueError(f"{label} must be a mapping")
    rule_type = data.get("type")
    if rule_type not in CONSTRAINT_TYPES:
        raise ValueError(f"{label} has unsupported type {rule_type!r}")
    _reject_unknown_keys(data, CONSTRAINT_KEYS[rule_type], label)
    comment = _optional_str(data, "comment", label)
    unless_all = _required_str_tuple(data, "unless_all", label) if "unless_all" in data else ()
    unless_any = _required_str_tuple(data, "unless_any", label) if "unless_any" in data else ()
    if unless_all and unless_any:
        raise ValueError(f"{label} cannot set both unless_all and unless_any")
    if rule_type == "error_if_override":
        macro = data.get("macro")
        message = data.get("message")
        if not isinstance(macro, str) or not macro:
            raise ValueError(f"{label} missing macro")
        if not isinstance(message, str) or not message:
            raise ValueError(f"{label} missing message")
        if not unless_all and not unless_any:
            raise ValueError(f"{label} requires unless_all or unless_any")
        return ConstraintRule(
            rule_type=rule_type,
            macro=macro,
            message=message,
            unless_all=unless_all,
            unless_any=unless_any,
            comment=comment,
        )
    if rule_type == "force_off":
        macros = _required_str_tuple(data, "macros", label)
        if not macros:
            raise ValueError(f"{label} macros must not be empty")
        if not unless_all and not unless_any:
            raise ValueError(f"{label} requires unless_all or unless_any")
        return ConstraintRule(
            rule_type=rule_type,
            macros=macros,
            unless_all=unless_all,
            unless_any=unless_any,
            comment=comment,
        )
    if rule_type == "force_value":
        macro = data.get("macro")
        when = data.get("when")
        then_value = data.get("then")
        else_value = data.get("else")
        if not isinstance(macro, str) or not macro:
            raise ValueError(f"{label} missing macro")
        if not isinstance(when, str) or not when:
            raise ValueError(f"{label} missing when")
        if then_value not in (0, 1) or type(then_value) is bool:
            raise ValueError(f"{label} then must be 0 or 1")
        if else_value not in (0, 1) or type(else_value) is bool:
            raise ValueError(f"{label} else must be 0 or 1")
        return ConstraintRule(
            rule_type=rule_type,
            macro=macro,
            when=when,
            then_value=int(then_value),
            else_value=int(else_value),
            comment=comment,
        )
    macro = data.get("macro")
    when_any = _required_str_tuple(data, "when_any", label)
    if not isinstance(macro, str) or not macro:
        raise ValueError(f"{label} missing macro")
    if not when_any:
        raise ValueError(f"{label} when_any must not be empty")
    return ConstraintRule(rule_type=rule_type, macro=macro, when_any=when_any, comment=comment)


def _parse_compile_spec(raw: Any) -> CompileSpec:
    if not isinstance(raw, dict):
        raise ValueError("compile section must be a mapping")
    _reject_unknown_keys(raw, COMPILE_KEYS, "compile")
    catalog_order = _required_str_tuple(raw, "catalog_order", "compile")
    if not catalog_order:
        raise ValueError("compile.catalog_order must not be empty")

    override_order = _required_str_tuple(raw, "override_order", "compile") if "override_order" in raw else ()
    for macro in override_order:
        _require_macro_name(macro, "compile.override_order macro")
    defaults_order = _required_str_tuple(raw, "defaults_order", "compile") if "defaults_order" in raw else ()
    for macro in defaults_order:
        _require_macro_name(macro, "compile.defaults_order macro")
    catalog_arrays_order = (
        _required_str_tuple(raw, "catalog_arrays_order", "compile") if "catalog_arrays_order" in raw else ()
    )
    for symbol in catalog_arrays_order:
        _require_identifier(symbol, "compile.catalog_arrays_order symbol")

    raw_only = raw.get("catalog_only")
    if not isinstance(raw_only, dict):
        raise ValueError("compile.catalog_only must be a mapping")
    catalog_only: Dict[str, CatalogOnlyRecord] = {}
    for key, data in raw_only.items():
        if not isinstance(data, dict):
            raise ValueError(f"compile.catalog_only.{key} must be a mapping")
        _require_identifier(key, f"compile.catalog_only key {key}")
        _reject_unknown_keys(data, CATALOG_ONLY_KEYS, f"compile.catalog_only.{key}")
        macro = data.get("macro")
        if not isinstance(macro, str) or not macro:
            raise ValueError(f"compile.catalog_only.{key} missing macro")
        _require_macro_name(macro, f"compile.catalog_only.{key} macro")
        default = _optional_bit(data, "default", key)
        track_override = _optional_bool(data, "track_override", key, False)
        default_comment = _optional_str(data, "default_comment", key)
        catalog_only[key] = CatalogOnlyRecord(
            macro=macro,
            default=default,
            track_override=track_override,
            entry=_parse_catalog_entry(key, data),
            default_comment=default_comment,
        )

    raw_extra = raw.get("extra_macros")
    if not isinstance(raw_extra, dict):
        raise ValueError("compile.extra_macros must be a mapping")
    extra_macros: Dict[str, ExtraMacro] = {}
    for macro, data in raw_extra.items():
        if not isinstance(macro, str) or not macro:
            raise ValueError("compile.extra_macros keys must be macro names")
        _require_macro_name(macro, "compile.extra_macros key")
        if not isinstance(data, dict):
            raise ValueError(f"compile.extra_macros.{macro} must be a mapping")
        _reject_unknown_keys(data, EXTRA_MACRO_KEYS, f"compile.extra_macros.{macro}")
        default = _optional_bit(data, "default", macro)
        if default is None:
            raise ValueError(f"compile.extra_macros.{macro} missing default")
        extra_macros[macro] = ExtraMacro(
            macro=macro,
            default=default,
            track_override=_optional_bool(data, "track_override", macro, False),
            default_comment=_optional_str(data, "default_comment", macro),
        )

    raw_constraints = raw.get("constraints")
    if not isinstance(raw_constraints, list):
        raise ValueError("compile.constraints must be a list")
    constraints = tuple(_parse_constraint(index, item) for index, item in enumerate(raw_constraints))

    raw_exts = raw.get("sleep_image_allowed_exts")
    if not isinstance(raw_exts, dict):
        raise ValueError("compile.sleep_image_allowed_exts must be a mapping")
    _reject_unknown_keys(raw_exts, SLEEP_EXTS_KEYS, "compile.sleep_image_allowed_exts")
    enabled_macro = raw_exts.get("enabled_macro")
    if isinstance(enabled_macro, str) and enabled_macro:
        _require_macro_name(enabled_macro, "compile.sleep_image_allowed_exts enabled_macro")
    if not isinstance(enabled_macro, str) or not enabled_macro:
        raise ValueError("compile.sleep_image_allowed_exts missing enabled_macro")
    when_enabled = _required_str_tuple(raw_exts, "when_enabled", "compile.sleep_image_allowed_exts")
    when_disabled = _required_str_tuple(raw_exts, "when_disabled", "compile.sleep_image_allowed_exts")
    if not when_enabled or not when_disabled:
        raise ValueError("compile.sleep_image_allowed_exts extension lists must not be empty")
    exts_comment = _optional_str(raw_exts, "comment", "compile.sleep_image_allowed_exts")

    return CompileSpec(
        catalog_order=catalog_order,
        catalog_only=MappingProxyType(catalog_only),
        extra_macros=MappingProxyType(extra_macros),
        constraints=constraints,
        sleep_image_allowed_exts=SleepImageExts(enabled_macro, when_enabled, when_disabled, exts_comment),
        override_order=override_order,
        defaults_order=defaults_order,
        catalog_arrays_order=catalog_arrays_order,
    )


def load_manifest(path: Path = MANIFEST_PATH) -> FeatureManifest:
    with open(path, "r", encoding="utf-8") as f:
        data = yaml.safe_load(f)
    return FeatureManifest(data)
