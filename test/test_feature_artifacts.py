import hashlib
import json
import subprocess
import sys
from pathlib import Path

import pytest
import yaml

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
sys.path.insert(0, str(ROOT / "test"))

from feature_manifest import ConstraintRule, FeatureManifest, load_manifest
from generate_feature_artifacts import (
    CATALOG_OUTPUT,
     DEFAULT_INCLUDE_GENERATED_BANNER,
    FLAGS_OUTPUT,
    HEADER_BANNER_LINE,
    JS_OUTPUT,
    MATRIX_OUTPUT,
    NOTICE,
    OUTPUT_PATHS,
    _unless_condition,
    compile_digest,
    generate_feature_catalog_cpp,
    generate_feature_flags_h,
    generate_outputs,
    manifest_digest,
    strip_generated_banner,
)
from parse_legacy_feature_catalog import (
    LEGACY_CATALOG_SHA256,
    catalog_core,
    parse_legacy_feature_catalog,
)

PACKET02_JS_SHA256 = "30a4e8d8c6bd454a8382271655bff20eaa88f0ba1efba0c698239b61129920b1"
PACKET02_MATRIX_SHA256 = "2df00aa6265690ae6b64f8fd0787b78b9a36a8ca44a55d08cab68150ad4040e0"
PACKET02_MANIFEST_DIGEST = "6f8aa859a56be0e42c9d68232830a366787573781a786467eb63f13a65261b28"
LEGACY_FLAGS_SHA256 = "1818d76d525cbe0180f47d273b0e0a19fbfc9e779ac88d1fe0ba7eb03a113285"

PRE_PACKET03_FLAGS = ROOT / "test/fixtures/pre_packet03_FeatureFlags.h"
PRE_PACKET03_CATALOG = ROOT / "test/fixtures/pre_packet03_FeatureCatalog.cpp"
PRE_PACKET03_YAML = ROOT / "test/fixtures/pre_packet03_features.yaml"
FIXTURE_PATH = ROOT / "test/fixtures/pre_packet03_feature_catalog.json"


def run_generator(*args, cwd=ROOT):
    return subprocess.run(
        [sys.executable, "scripts/generate_feature_artifacts.py", *args],
        cwd=cwd,
        capture_output=True,
        text=True,
    )


def test_packet02_outputs_are_unchanged():
    manifest = load_manifest(PRE_PACKET03_YAML)
    assert manifest_digest(manifest) == PACKET02_MANIFEST_DIGEST
    outputs = generate_outputs(manifest, include_generated_banner=False)
    assert hashlib.sha256(outputs[JS_OUTPUT]).hexdigest() == PACKET02_JS_SHA256
    assert hashlib.sha256(outputs[MATRIX_OUTPUT]).hexdigest() == PACKET02_MATRIX_SHA256


def test_pre_packet03_byte_parity():
    assert hashlib.sha256(PRE_PACKET03_FLAGS.read_bytes()).hexdigest() == LEGACY_FLAGS_SHA256
    assert hashlib.sha256(PRE_PACKET03_CATALOG.read_bytes()).hexdigest() == LEGACY_CATALOG_SHA256

    pre_manifest = load_manifest(PRE_PACKET03_YAML)
    pre_outputs = generate_outputs(pre_manifest, include_generated_banner=False)
    assert pre_outputs[FLAGS_OUTPUT] == PRE_PACKET03_FLAGS.read_bytes()
    assert pre_outputs[CATALOG_OUTPUT] == PRE_PACKET03_CATALOG.read_bytes()

    if (ROOT / "config/features.yaml").read_bytes() == PRE_PACKET03_YAML.read_bytes():
        live_flags = strip_generated_banner((ROOT / FLAGS_OUTPUT).read_text(encoding="utf-8")).encode("utf-8")
        live_catalog = strip_generated_banner((ROOT / CATALOG_OUTPUT).read_text(encoding="utf-8")).encode("utf-8")
        assert live_flags == PRE_PACKET03_FLAGS.read_bytes()
        assert live_catalog == PRE_PACKET03_CATALOG.read_bytes()


def test_generation_is_deterministic_and_honors_output_root(tmp_path):
    first = run_generator("--output-root", str(tmp_path))
    assert first.returncode == 0, first.stderr + first.stdout
    first_bytes = {path: (tmp_path / path).read_bytes() for path in OUTPUT_PATHS}

    second = run_generator("--output-root", str(tmp_path))
    assert second.returncode == 0, second.stderr + second.stdout
    for path, content in first_bytes.items():
        assert (tmp_path / path).read_bytes() == content
        assert (ROOT / path).read_bytes() == content

    if DEFAULT_INCLUDE_GENERATED_BANNER:
        digest = compile_digest(load_manifest())
        for path in (FLAGS_OUTPUT, CATALOG_OUTPUT):
            text = first_bytes[path].decode("utf-8")
            assert HEADER_BANNER_LINE in text
            assert NOTICE in text
            assert f"Compile digest: sha256:{digest}" in text

    check = run_generator("--output-root", str(tmp_path), "--check")
    assert check.returncode == 0, check.stderr + check.stdout
    for path, content in first_bytes.items():
        assert (tmp_path / path).read_bytes() == content


def test_check_mode_does_not_mutate_repo_outputs():
    before = {path: (ROOT / path).read_bytes() for path in OUTPUT_PATHS}
    check = run_generator("--check")
    assert check.returncode == 0, check.stderr + check.stdout
    after = {path: (ROOT / path).read_bytes() for path in OUTPUT_PATHS}
    assert after == before


def test_check_detects_missing_or_stale_individual_outputs(tmp_path):
    generated = run_generator("--output-root", str(tmp_path))
    assert generated.returncode == 0, generated.stderr + generated.stdout

    for relative in OUTPUT_PATHS:
        target = tmp_path / relative
        original = target.read_bytes()
        target.unlink()
        missing = run_generator("--output-root", str(tmp_path), "--check")
        assert missing.returncode != 0
        assert str(relative) in missing.stdout
        target.write_bytes(original + b"\n")
        stale = run_generator("--output-root", str(tmp_path), "--check")
        assert stale.returncode != 0
        assert str(relative) in stale.stdout
        target.write_bytes(original)
        restored = run_generator("--output-root", str(tmp_path), "--check")
        assert restored.returncode == 0, restored.stderr + restored.stdout


def test_frozen_pre_packet03_catalog_fixture():
    assert hashlib.sha256(PRE_PACKET03_CATALOG.read_bytes()).hexdigest() == LEGACY_CATALOG_SHA256

    fixture = json.loads(FIXTURE_PATH.read_text(encoding="utf-8"))
    assert fixture["provenance"]["legacy_cpp_sha256"] == LEGACY_CATALOG_SHA256
    legacy_entries = parse_legacy_feature_catalog(PRE_PACKET03_CATALOG)
    assert [catalog_core(entry) for entry in fixture["entries"]] == [
        catalog_core(entry) for entry in legacy_entries
    ]

    generated = [entry.to_dict() for entry in load_manifest(PRE_PACKET03_YAML).catalog_entries()]
    assert generated == fixture["entries"]
    assert len(fixture["entries"]) == 52
    user_fonts = next(entry for entry in fixture["entries"] if entry["key"] == "user_fonts")
    assert user_fonts["enabled"] == "false"
    epub_gif = next(entry for entry in fixture["entries"] if entry["key"] == "epub_gif")
    assert epub_gif["requires_all"] == ["book_images"]
    smart_network = next(entry for entry in fixture["entries"] if entry["key"] == "smart_network")
    assert smart_network["requires_all"] == ["background_server"]
    terminus = next(entry for entry in fixture["entries"] if entry["key"] == "terminus_sleep")
    assert terminus["requires_all"] == ["background_server"]
    pokemon = next(entry for entry in fixture["entries"] if entry["key"] == "pokemon_party")
    assert pokemon["empty_requires_all_array"] is True
    keys = {entry["key"] for entry in fixture["entries"]}
    assert "ble_page_turner" not in keys
    assert "dictionary_lookup" not in keys
    assert "lua_plugins" not in keys
    assert "remote_control" not in keys
    assert {"bookmarks", "global_status_bar", "trmnl_switch", "epub_gif", "smart_network"} <= keys


def test_unless_all_emits_or_of_negations_unless_any_emits_and():
    unless_all = ConstraintRule(
        rule_type="force_off",
        macros=("ENABLE_BOOK_IMAGES",),
        unless_all=("ENABLE_EPUB_SUPPORT", "ENABLE_MARKDOWN"),
    )
    unless_any = ConstraintRule(
        rule_type="force_off",
        macros=("ENABLE_BOOK_IMAGES",),
        unless_any=("ENABLE_EPUB_SUPPORT", "ENABLE_MARKDOWN"),
    )
    assert _unless_condition(unless_all) == "!ENABLE_EPUB_SUPPORT || !ENABLE_MARKDOWN"
    assert _unless_condition(unless_any) == "!ENABLE_EPUB_SUPPORT && !ENABLE_MARKDOWN"
    assert (
        _unless_condition(
            ConstraintRule(
                rule_type="force_off",
                macros=("ENABLE_HYPHENATION",),
                unless_all=("ENABLE_EPUB_SUPPORT",),
            )
        )
        == "!ENABLE_EPUB_SUPPORT"
    )


def test_multi_macro_unless_rules_emit_in_generated_constraints():
    data = yaml.safe_load(PRE_PACKET03_YAML.read_text(encoding="utf-8"))
    data["compile"]["constraints"] = [
        {
            "type": "force_off",
            "macros": ["ENABLE_BOOK_IMAGES"],
            "unless_all": ["ENABLE_EPUB_SUPPORT", "ENABLE_MARKDOWN"],
        },
        {
            "type": "error_if_override",
            "macro": "ENABLE_BOOK_IMAGES",
            "unless_any": ["ENABLE_EPUB_SUPPORT", "ENABLE_MARKDOWN"],
            "message": "ENABLE_BOOK_IMAGES requires ENABLE_EPUB_SUPPORT=1 or ENABLE_MARKDOWN=1",
        },
    ]
    generated = generate_feature_flags_h(FeatureManifest(data), "test")
    assert "#if !ENABLE_EPUB_SUPPORT || !ENABLE_MARKDOWN" in generated
    assert (
        "#if !ENABLE_EPUB_SUPPORT && !ENABLE_MARKDOWN && FEATURE_OVERRIDE_ENABLE_BOOK_IMAGES && ENABLE_BOOK_IMAGES"
        in generated
    )


def test_rejects_unknown_and_injected_enabled_expressions():
    data = yaml.safe_load(PRE_PACKET03_YAML.read_text(encoding="utf-8"))
    data["features"]["user_fonts"]["catalog_enabled"] = 'ENABLE_USER_FONTS != 0 || system("rm")'
    with pytest.raises(ValueError, match="enabled expression"):
        FeatureManifest(data)

    data = yaml.safe_load(PRE_PACKET03_YAML.read_text(encoding="utf-8"))
    data["features"]["user_fonts"]["catalog_enabled"] = "ENABLE_NOT_A_MACRO != 0"
    with pytest.raises(ValueError, match="unknown macro"):
        FeatureManifest(data)

    data = yaml.safe_load(PRE_PACKET03_YAML.read_text(encoding="utf-8"))
    data["features"]["bookerly_fonts"]["catalog_enabled"] = "ENABLE_BOOKERLY_FONTS == 1"
    with pytest.raises(ValueError, match="enabled expression"):
        FeatureManifest(data)


def test_rejects_unknown_constraint_and_sleep_macros():
    data = yaml.safe_load(PRE_PACKET03_YAML.read_text(encoding="utf-8"))
    data["compile"]["constraints"].append(
        {
            "type": "force_off",
            "macros": ["ENABLE_NOT_A_REAL_MACRO"],
            "unless_all": ["ENABLE_EPUB_SUPPORT"],
        }
    )
    with pytest.raises(ValueError, match="unknown macro ENABLE_NOT_A_REAL_MACRO"):
        FeatureManifest(data)

    data = yaml.safe_load(PRE_PACKET03_YAML.read_text(encoding="utf-8"))
    data["compile"]["sleep_image_allowed_exts"]["enabled_macro"] = "ENABLE_NOPE"
    with pytest.raises(ValueError, match="enabled_macro ENABLE_NOPE is unknown"):
        FeatureManifest(data)

    data = yaml.safe_load(PRE_PACKET03_YAML.read_text(encoding="utf-8"))
    data["compile"]["constraints"][0]["unless_all"] = ["ENABLE_MARKDWON"]
    with pytest.raises(ValueError, match="unknown macro ENABLE_MARKDWON"):
        FeatureManifest(data)


def _production_yaml():
    return yaml.safe_load(PRE_PACKET03_YAML.read_text(encoding="utf-8"))


def test_rejects_malformed_feature_and_catalog_identifiers():
    data = _production_yaml()
    record = data["features"].pop("bookerly_fonts")
    data["features"]["books-tab"] = record
    with pytest.raises(ValueError, match="safe generated C\\+\\+ identifier"):
        FeatureManifest(data)

    data = _production_yaml()
    data["features"]["bookerly_fonts"]["macro"] = "ENABLE_bookerly"
    with pytest.raises(ValueError, match="not a valid ENABLE_\\* name"):
        FeatureManifest(data)

    data = _production_yaml()
    only = data["compile"]["catalog_only"].pop("bookmarks")
    data["compile"]["catalog_only"]["book-marks"] = only
    data["compile"]["catalog_order"] = [
        "book-marks" if key == "bookmarks" else key for key in data["compile"]["catalog_order"]
    ]
    with pytest.raises(ValueError, match="safe generated C\\+\\+ identifier"):
        FeatureManifest(data)

    data = _production_yaml()
    data["compile"]["catalog_only"]["bookmarks"]["macro"] = "ENABLE_bookmarks"
    with pytest.raises(ValueError, match="not a valid ENABLE_\\* name"):
        FeatureManifest(data)

    data = _production_yaml()
    extra = data["compile"]["extra_macros"].pop("ENABLE_DOUBLE_TAP_ACTION")
    data["compile"]["extra_macros"]["ENABLE_Double_TAP"] = extra
    with pytest.raises(ValueError, match="not a valid ENABLE_\\* name"):
        FeatureManifest(data)


def test_rejects_typo_fields_on_records_and_constraint_types():
    data = _production_yaml()
    data["features"]["bookerly_fonts"]["track_overide"] = True
    with pytest.raises(ValueError, match="unknown properties: track_overide"):
        FeatureManifest(data)

    data = _production_yaml()
    data["compile"]["catalog_lable"] = []
    with pytest.raises(ValueError, match="unknown properties: catalog_lable"):
        FeatureManifest(data)

    data = _production_yaml()
    data["compile"]["catalog_only"]["bookmarks"]["defualt"] = 1
    with pytest.raises(ValueError, match="unknown properties: defualt"):
        FeatureManifest(data)

    data = _production_yaml()
    data["compile"]["extra_macros"]["ENABLE_DOUBLE_TAP_ACTION"]["macro"] = "ENABLE_DOUBLE_TAP_ACTION"
    with pytest.raises(ValueError, match="unknown properties: macro"):
        FeatureManifest(data)

    data = _production_yaml()
    data["compile"]["sleep_image_allowed_exts"]["enabled_macros"] = "ENABLE_IMAGE_SLEEP"
    with pytest.raises(ValueError, match="unknown properties: enabled_macros"):
        FeatureManifest(data)

    data = _production_yaml()
    data["compile"]["constraints"][0]["unless_al"] = ["ENABLE_INTEGRATIONS"]
    with pytest.raises(ValueError, match="unknown properties: unless_al"):
        FeatureManifest(data)

    data = _production_yaml()
    force_off = next(
        index
        for index, rule in enumerate(data["compile"]["constraints"])
        if rule["type"] == "force_off"
    )
    data["compile"]["constraints"][force_off]["message"] = "unused"
    with pytest.raises(ValueError, match="unknown properties: message"):
        FeatureManifest(data)

    data = _production_yaml()
    force_value = next(
        index
        for index, rule in enumerate(data["compile"]["constraints"])
        if rule["type"] == "force_value"
    )
    data["compile"]["constraints"][force_value]["unless_all"] = ["ENABLE_CALIBRE_SYNC"]
    with pytest.raises(ValueError, match="unknown properties: unless_all"):
        FeatureManifest(data)

    data = _production_yaml()
    derived = next(
        index
        for index, rule in enumerate(data["compile"]["constraints"])
        if rule["type"] == "derived_ifndef"
    )
    data["compile"]["constraints"][derived]["then"] = 1
    with pytest.raises(ValueError, match="unknown properties: then"):
        FeatureManifest(data)


def test_error_if_override_requires_override_tracking():
    data = _production_yaml()
    data["features"]["koreader_sync"]["track_override"] = False
    with pytest.raises(ValueError, match="must set track_override"):
        FeatureManifest(data)


def test_reordering_features_mapping_does_not_change_compile_digest_or_outputs():
    data = _production_yaml()
    original = FeatureManifest(data)
    digest = compile_digest(original)
    outputs = generate_outputs(original)
    reversed_features = {key: data["features"][key] for key in reversed(list(data["features"]))}
    data["features"] = reversed_features
    reordered = FeatureManifest(data)
    assert compile_digest(reordered) == digest
    assert generate_outputs(reordered)[FLAGS_OUTPUT] == outputs[FLAGS_OUTPUT]
    assert generate_outputs(reordered)[CATALOG_OUTPUT] == outputs[CATALOG_OUTPUT]

    load_bearing = _production_yaml()
    load_bearing["compile"]["catalog_order"] = list(reversed(load_bearing["compile"]["catalog_order"]))
    assert compile_digest(FeatureManifest(load_bearing)) != digest

    load_bearing = _production_yaml()
    load_bearing["compile"]["constraints"] = list(reversed(load_bearing["compile"]["constraints"]))
    assert compile_digest(FeatureManifest(load_bearing)) != digest
