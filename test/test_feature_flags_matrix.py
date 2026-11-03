import hashlib
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))

from feature_manifest import load_manifest

INCLUDE = ROOT / "include"
SOURCE = """
#include "FeatureFlags.h"
int feature_flags_probe(void) { return ENABLE_EPUB_SUPPORT; }
"""

PRE_PACKET03_DEFAULT_MACROS = {
    "ENABLE_BOOKERLY_FONTS": 1,
    "ENABLE_NOTOSANS_FONTS": 0,
    "ENABLE_OPENDYSLEXIC_FONTS": 0,
    "ENABLE_LEXENDDECA_FONTS": 0,
    "ENABLE_BITTER_FONTS": 0,
    "ENABLE_CHAREINK_FONTS": 0,
    "ENABLE_IMAGE_SLEEP": 1,
    "ENABLE_BOOK_IMAGES": 1,
    "ENABLE_EPUB_GIF": 0,
    "ENABLE_MARKDOWN": 1,
    "ENABLE_INTEGRATIONS": 0,
    "ENABLE_KOREADER_SYNC": 0,
    "ENABLE_CALIBRE_SYNC": 0,
    "ENABLE_BACKGROUND_SERVER": 1,
    "ENABLE_SMART_NETWORK": 1,
    "ENABLE_OPDS": 0,
    "ENABLE_BOOKS_TAB_UI": 0,
    "ENABLE_HOME_MEDIA_PICKER": 1,
    "ENABLE_POKEMON_WALLPAPER_PLUGIN": 1,
    "ENABLE_POKEMON_PARTY": 1,
    "ENABLE_WEB_WALLPAPER_PLUGIN": 0,
    "ENABLE_ANKI_SUPPORT": 0,
    "ENABLE_TEXT_SELECTION": 1,
    "ENABLE_ANNOTATIONS": 1,
    "ENABLE_PER_BOOK_SETTINGS": 1,
    "ENABLE_LUA_PLUGINS": 0,
    "ENABLE_CLAUDE_BRIDGE": 0,
    "ENABLE_FLOW_THEME": 0,
    "ENABLE_TRMNL_SWITCH": 0,
    "ENABLE_TERMINUS_SLEEP": 0,
    "ENABLE_EPUB_SUPPORT": 1,
    "ENABLE_HYPHENATION": 1,
    "ENABLE_XTC_SUPPORT": 1,
    "ENABLE_LYRA_THEME": 1,
    "ENABLE_OTA_UPDATES": 1,
    "ENABLE_TODO_PLANNER": 1,
    "ENABLE_NOTES": 1,
    "ENABLE_DARK_MODE": 1,
    "ENABLE_VISUAL_COVER_PICKER": 1,
    "ENABLE_BLE_WIFI_PROVISIONING": 1,
    "ENABLE_WEB_WIFI_SETUP": 1,
    "ENABLE_REMOTE_CONTROL": 1,
    "ENABLE_REMOTE_KEYBOARD_INPUT": 1,
    "ENABLE_GLOBAL_STATUS_BAR": 1,
    "ENABLE_GLOBAL_LANDSCAPE": 0,
    "ENABLE_DOUBLE_TAP_ACTION": 1,
    "ENABLE_WIFI_CLOCK": 1,
    "ENABLE_ROMAN_CLOCK_SLEEP": 1,
    "ENABLE_HAIKU_CLOCK": 1,
    "ENABLE_READING_STATS": 1,
    "ENABLE_MINIMAL_THEME": 1,
    "ENABLE_FOCUS_READING": 1,
    "ENABLE_GUIDE_DOTS": 1,
    "ENABLE_BOOKMARKS": 1,
    "ENABLE_TIMED_SLEEP_REFRESH": 1,
}


def current_default_macros():
    manifest = load_manifest()
    macros = dict(manifest.macro_defaults())
    macros["ENABLE_TIMED_SLEEP_REFRESH"] = 1
    return macros


def current_absent_macros():
    manifest = load_manifest()
    return tuple(feat.macro for feat in manifest.features.values() if feat.default is None)


def preprocess(tmp_path, defines=None):
    source = tmp_path / "probe.c"
    source.write_text(SOURCE, encoding="utf-8")
    command = ["g++", "-E", "-dM", "-I", str(INCLUDE), str(source)]
    for item in defines or []:
        command.append(f"-D{item}")
    return subprocess.run(command, capture_output=True, text=True)


def compile_probe(tmp_path, defines=None):
    source = tmp_path / "probe.c"
    source.write_text(SOURCE, encoding="utf-8")
    output = tmp_path / "probe.o"
    command = ["g++", "-c", "-I", str(INCLUDE), str(source), "-o", str(output)]
    for item in defines or []:
        command.append(f"-D{item}")
    return subprocess.run(command, capture_output=True, text=True)


def defined_macros(stdout):
    values = {}
    for line in stdout.splitlines():
        if not line.startswith("#define "):
            continue
        parts = line.split(maxsplit=2)
        if len(parts) == 2:
            values[parts[1]] = ""
        elif len(parts) == 3:
            values[parts[1]] = parts[2]
    return values


def assert_success(tmp_path, defines=None, expected=None, absent=()):
    result = preprocess(tmp_path, defines)
    assert result.returncode == 0, result.stderr
    macros = defined_macros(result.stdout)
    for name, value in (expected or {}).items():
        assert name in macros, name
        assert macros[name] == str(value), f"{name}={macros[name]!r} expected {value!r}"
    for name in absent:
        assert name not in macros, name
    return macros


def assert_error(tmp_path, defines, message):
    result = compile_probe(tmp_path, defines)
    assert result.returncode != 0
    assert message in result.stderr


def test_default_macro_map(tmp_path):
    expected = {**PRE_PACKET03_DEFAULT_MACROS, **current_default_macros()}
    macros = assert_success(tmp_path, expected=expected, absent=current_absent_macros())
    assert macros["SLEEP_IMAGE_ALLOWED_EXTS"] == '{".bmp", ".png", ".jpg", ".jpeg"}'


def test_explicit_overrides(tmp_path):
    defaults = current_default_macros()
    assert_success(
        tmp_path,
        defines=["ENABLE_MARKDOWN=0", "ENABLE_NOTES=0", "ENABLE_GLOBAL_LANDSCAPE=1", "ENABLE_EPUB_GIF=1"],
        expected={
            **defaults,
            "ENABLE_MARKDOWN": 0,
            "ENABLE_NOTES": 0,
            "ENABLE_GLOBAL_LANDSCAPE": 1,
            "ENABLE_EPUB_GIF": 1,
        },
    )


def test_forced_off_without_override_does_not_error(tmp_path):
    assert_success(
        tmp_path,
        defines=["ENABLE_EPUB_SUPPORT=0"],
        expected={
            "ENABLE_EPUB_SUPPORT": 0,
            "ENABLE_HYPHENATION": 0,
            "ENABLE_TEXT_SELECTION": 0,
            "ENABLE_PER_BOOK_SETTINGS": 0,
            "ENABLE_ANNOTATIONS": 0,
            "ENABLE_BOOK_IMAGES": 1,
            "ENABLE_EPUB_GIF": 0,
            "ENABLE_FOCUS_READING": 1,
            "ENABLE_GUIDE_DOTS": 1,
            "ENABLE_BOOKMARKS": 1,
        },
    )
    assert_success(
        tmp_path,
        defines=["ENABLE_REMOTE_CONTROL=0"],
        expected={
            "ENABLE_REMOTE_CONTROL": 0,
            "ENABLE_REMOTE_KEYBOARD_INPUT": 0,
        },
    )
    assert_success(
        tmp_path,
        defines=["ENABLE_EPUB_SUPPORT=0", "ENABLE_MARKDOWN=0"],
        expected={
            "ENABLE_BOOK_IMAGES": 0,
            "ENABLE_EPUB_GIF": 0,
            "ENABLE_FOCUS_READING": 0,
            "ENABLE_GUIDE_DOTS": 0,
            "ENABLE_BOOKMARKS": 1,
        },
    )


def test_expected_error_cases(tmp_path):
    assert_error(
        tmp_path,
        ["ENABLE_KOREADER_SYNC=1"],
        "ENABLE_KOREADER_SYNC requires ENABLE_INTEGRATIONS=1",
    )
    assert_error(
        tmp_path,
        ["ENABLE_CALIBRE_SYNC=1"],
        "ENABLE_CALIBRE_SYNC requires ENABLE_INTEGRATIONS=1",
    )
    assert_error(
        tmp_path,
        ["ENABLE_OPDS=1"],
        "ENABLE_OPDS requires ENABLE_CALIBRE_SYNC=1",
    )
    assert_error(
        tmp_path,
        ["ENABLE_HYPHENATION=1", "ENABLE_EPUB_SUPPORT=0"],
        "ENABLE_HYPHENATION requires ENABLE_EPUB_SUPPORT=1",
    )
    assert_error(
        tmp_path,
        ["ENABLE_BOOK_IMAGES=1", "ENABLE_EPUB_SUPPORT=0", "ENABLE_MARKDOWN=0"],
        "ENABLE_BOOK_IMAGES requires ENABLE_EPUB_SUPPORT=1 or ENABLE_MARKDOWN=1",
    )
    assert_error(
        tmp_path,
        ["ENABLE_EPUB_GIF=1", "ENABLE_BOOK_IMAGES=0"],
        "ENABLE_EPUB_GIF requires ENABLE_BOOK_IMAGES=1",
    )
    assert_error(
        tmp_path,
        ["ENABLE_REMOTE_KEYBOARD_INPUT=1", "ENABLE_REMOTE_CONTROL=0"],
        "ENABLE_REMOTE_KEYBOARD_INPUT requires ENABLE_REMOTE_CONTROL=1",
    )
    assert_error(
        tmp_path,
        ["ENABLE_OPENDYSLEXIC_FONTS=1", "ENABLE_BOOKERLY_FONTS=0"],
        "ENABLE_OPENDYSLEXIC_FONTS requires at least one full-charset font",
    )
    assert_error(
        tmp_path,
        ["ENABLE_FOCUS_READING=1", "ENABLE_EPUB_SUPPORT=0", "ENABLE_MARKDOWN=0"],
        "ENABLE_FOCUS_READING requires ENABLE_EPUB_SUPPORT=1 or ENABLE_MARKDOWN=1",
    )
    assert_error(
        tmp_path,
        ["ENABLE_GUIDE_DOTS=1", "ENABLE_EPUB_SUPPORT=0", "ENABLE_MARKDOWN=0"],
        "ENABLE_GUIDE_DOTS requires ENABLE_EPUB_SUPPORT=1 or ENABLE_MARKDOWN=1",
    )
    assert_error(
        tmp_path,
        [
            "ENABLE_BOOKMARKS=1",
            "ENABLE_EPUB_SUPPORT=0",
            "ENABLE_MARKDOWN=0",
            "ENABLE_XTC_SUPPORT=0",
        ],
        "ENABLE_BOOKMARKS requires ENABLE_EPUB_SUPPORT=1, ENABLE_MARKDOWN=1, or ENABLE_XTC_SUPPORT=1",
    )
    assert_error(
        tmp_path,
        ["ENABLE_ROMAN_CLOCK_SLEEP=1", "ENABLE_WIFI_CLOCK=0"],
        "ENABLE_ROMAN_CLOCK_SLEEP requires ENABLE_WIFI_CLOCK=1",
    )


def test_calibre_forces_opds(tmp_path):
    assert_success(
        tmp_path,
        defines=["ENABLE_INTEGRATIONS=1", "ENABLE_CALIBRE_SYNC=1"],
        expected={
            "ENABLE_INTEGRATIONS": 1,
            "ENABLE_CALIBRE_SYNC": 1,
            "ENABLE_OPDS": 1,
        },
    )
    assert_success(
        tmp_path,
        defines=["ENABLE_INTEGRATIONS=1", "ENABLE_CALIBRE_SYNC=1", "ENABLE_OPDS=0"],
        expected={"ENABLE_OPDS": 1},
    )
    assert_success(
        tmp_path,
        defines=["ENABLE_INTEGRATIONS=1", "ENABLE_CALIBRE_SYNC=0", "ENABLE_OPDS=0"],
        expected={"ENABLE_OPDS": 0},
    )


def test_timed_refresh_derivation(tmp_path):
    assert_success(tmp_path, expected={"ENABLE_TIMED_SLEEP_REFRESH": 1})
    assert_success(
        tmp_path,
        defines=["ENABLE_ROMAN_CLOCK_SLEEP=0", "ENABLE_HAIKU_CLOCK=0"],
        expected={"ENABLE_TIMED_SLEEP_REFRESH": 0},
    )
    assert_success(
        tmp_path,
        defines=[
            "ENABLE_TERMINUS_SLEEP=1",
            "ENABLE_ROMAN_CLOCK_SLEEP=0",
            "ENABLE_HAIKU_CLOCK=0",
        ],
        expected={"ENABLE_TIMED_SLEEP_REFRESH": 1},
    )
    assert_success(
        tmp_path,
        defines=["ENABLE_TIMED_SLEEP_REFRESH=0"],
        expected={"ENABLE_TIMED_SLEEP_REFRESH": 0},
    )


def test_sleep_image_extension_list_follows_image_sleep(tmp_path):
    macros = assert_success(tmp_path, defines=["ENABLE_IMAGE_SLEEP=0"])
    assert macros["SLEEP_IMAGE_ALLOWED_EXTS"] == '{".bmp"}'


LEGACY_FLAGS = ROOT / "test/fixtures/pre_packet03_FeatureFlags.h"
LEGACY_FLAGS_SHA256 = "1818d76d525cbe0180f47d273b0e0a19fbfc9e779ac88d1fe0ba7eb03a113285"


def feature_macro_map(macros):
    return {
        name: value
        for name, value in macros.items()
        if name.startswith("ENABLE_") or name.startswith("FEATURE_OVERRIDE_") or name == "SLEEP_IMAGE_ALLOWED_EXTS"
    }


def preprocess_header(tmp_path, include_dir, defines=None):
    source = tmp_path / "legacy_probe.c"
    source.write_text(SOURCE, encoding="utf-8")
    command = ["g++", "-E", "-dM", "-I", str(include_dir), str(source)]
    for item in defines or []:
        command.append(f"-D{item}")
    return subprocess.run(command, capture_output=True, text=True)


def compile_header(tmp_path, include_dir, defines=None):
    source = tmp_path / "legacy_probe.c"
    source.write_text(SOURCE, encoding="utf-8")
    output = tmp_path / "legacy_probe.o"
    command = ["g++", "-c", "-I", str(include_dir), str(source), "-o", str(output)]
    for item in defines or []:
        command.append(f"-D{item}")
    return subprocess.run(command, capture_output=True, text=True)


def legacy_include(tmp_path):
    include_dir = tmp_path / "legacy_include"
    include_dir.mkdir()
    (include_dir / "FeatureFlags.h").write_bytes(LEGACY_FLAGS.read_bytes())
    return include_dir


DIFF_CASES = [
    ("default", None, None),
    ("books_tab_error", ["ENABLE_BOOKS_TAB_UI=1"], "ENABLE_BOOKS_TAB_UI requires ENABLE_OPDS=1"),
    (
        "books_tab_ok",
        ["ENABLE_INTEGRATIONS=1", "ENABLE_CALIBRE_SYNC=1", "ENABLE_OPDS=1", "ENABLE_BOOKS_TAB_UI=1"],
        None,
    ),
    ("haiku_wifi_error", ["ENABLE_HAIKU_CLOCK=1", "ENABLE_WIFI_CLOCK=0"], "ENABLE_HAIKU_CLOCK requires ENABLE_WIFI_CLOCK=1"),
    ("haiku_wifi_ok", ["ENABLE_HAIKU_CLOCK=1", "ENABLE_WIFI_CLOCK=1"], None),
    (
        "roman_wifi_error",
        ["ENABLE_ROMAN_CLOCK_SLEEP=1", "ENABLE_WIFI_CLOCK=0"],
        "ENABLE_ROMAN_CLOCK_SLEEP requires ENABLE_WIFI_CLOCK=1",
    ),
    (
        "bookmarks_all_formats_off_error",
        [
            "ENABLE_BOOKMARKS=1",
            "ENABLE_EPUB_SUPPORT=0",
            "ENABLE_MARKDOWN=0",
            "ENABLE_XTC_SUPPORT=0",
        ],
        "ENABLE_BOOKMARKS requires ENABLE_EPUB_SUPPORT=1, ENABLE_MARKDOWN=1, or ENABLE_XTC_SUPPORT=1",
    ),
    (
        "bookmarks_all_formats_off_force_off",
        ["ENABLE_EPUB_SUPPORT=0", "ENABLE_MARKDOWN=0", "ENABLE_XTC_SUPPORT=0"],
        None,
    ),
    (
        "annotation_per_book_force_off",
        ["ENABLE_EPUB_SUPPORT=0"],
        None,
    ),
    (
        "opds_force_on",
        ["ENABLE_INTEGRATIONS=1", "ENABLE_CALIBRE_SYNC=1"],
        None,
    ),
    (
        "opds_force_on_despite_off",
        ["ENABLE_INTEGRATIONS=1", "ENABLE_CALIBRE_SYNC=1", "ENABLE_OPDS=0"],
        None,
    ),
    (
        "opds_force_off",
        ["ENABLE_INTEGRATIONS=1", "ENABLE_CALIBRE_SYNC=0"],
        None,
    ),
    (
        "opds_error",
        ["ENABLE_OPDS=1"],
        "ENABLE_OPDS requires ENABLE_CALIBRE_SYNC=1",
    ),
    (
        "koreader_error",
        ["ENABLE_KOREADER_SYNC=1"],
        "ENABLE_KOREADER_SYNC requires ENABLE_INTEGRATIONS=1",
    ),
    (
        "koreader_ok",
        ["ENABLE_INTEGRATIONS=1", "ENABLE_KOREADER_SYNC=1"],
        None,
    ),
    (
        "calibre_error",
        ["ENABLE_CALIBRE_SYNC=1"],
        "ENABLE_CALIBRE_SYNC requires ENABLE_INTEGRATIONS=1",
    ),
    (
        "integrations_force_off_sync",
        ["ENABLE_INTEGRATIONS=0"],
        None,
    ),
    (
        "hyphenation_error",
        ["ENABLE_HYPHENATION=1", "ENABLE_EPUB_SUPPORT=0"],
        "ENABLE_HYPHENATION requires ENABLE_EPUB_SUPPORT=1",
    ),
    (
        "hyphenation_force_off",
        ["ENABLE_EPUB_SUPPORT=0"],
        None,
    ),
    (
        "book_images_error",
        ["ENABLE_BOOK_IMAGES=1", "ENABLE_EPUB_SUPPORT=0", "ENABLE_MARKDOWN=0"],
        "ENABLE_BOOK_IMAGES requires ENABLE_EPUB_SUPPORT=1 or ENABLE_MARKDOWN=1",
    ),
    (
        "book_images_force_off",
        ["ENABLE_EPUB_SUPPORT=0", "ENABLE_MARKDOWN=0"],
        None,
    ),
    (
        "epub_gif_error",
        ["ENABLE_EPUB_GIF=1", "ENABLE_BOOK_IMAGES=0"],
        "ENABLE_EPUB_GIF requires ENABLE_BOOK_IMAGES=1",
    ),
    (
        "epub_gif_force_off",
        ["ENABLE_BOOK_IMAGES=0"],
        None,
    ),
    (
        "remote_keyboard_error",
        ["ENABLE_REMOTE_KEYBOARD_INPUT=1", "ENABLE_REMOTE_CONTROL=0"],
        "ENABLE_REMOTE_KEYBOARD_INPUT requires ENABLE_REMOTE_CONTROL=1",
    ),
    (
        "remote_keyboard_force_off",
        ["ENABLE_REMOTE_CONTROL=0"],
        None,
    ),
    (
        "opendyslexic_error",
        [
            "ENABLE_OPENDYSLEXIC_FONTS=1",
            "ENABLE_BOOKERLY_FONTS=0",
            "ENABLE_NOTOSANS_FONTS=0",
            "ENABLE_LEXENDDECA_FONTS=0",
            "ENABLE_BITTER_FONTS=0",
            "ENABLE_CHAREINK_FONTS=0",
        ],
        "ENABLE_OPENDYSLEXIC_FONTS requires at least one full-charset font",
    ),
    (
        "opendyslexic_force_off",
        [
            "ENABLE_BOOKERLY_FONTS=0",
            "ENABLE_NOTOSANS_FONTS=0",
            "ENABLE_LEXENDDECA_FONTS=0",
            "ENABLE_BITTER_FONTS=0",
            "ENABLE_CHAREINK_FONTS=0",
        ],
        None,
    ),
    (
        "focus_error",
        ["ENABLE_FOCUS_READING=1", "ENABLE_EPUB_SUPPORT=0", "ENABLE_MARKDOWN=0"],
        "ENABLE_FOCUS_READING requires ENABLE_EPUB_SUPPORT=1 or ENABLE_MARKDOWN=1",
    ),
    (
        "guide_error",
        ["ENABLE_GUIDE_DOTS=1", "ENABLE_EPUB_SUPPORT=0", "ENABLE_MARKDOWN=0"],
        "ENABLE_GUIDE_DOTS requires ENABLE_EPUB_SUPPORT=1 or ENABLE_MARKDOWN=1",
    ),
    (
        "focus_guide_force_off",
        ["ENABLE_EPUB_SUPPORT=0", "ENABLE_MARKDOWN=0"],
        None,
    ),
    ("timed_default", None, None),
    (
        "timed_derived_off",
        ["ENABLE_ROMAN_CLOCK_SLEEP=0", "ENABLE_HAIKU_CLOCK=0"],
        None,
    ),
    (
        "timed_derived_terminus",
        ["ENABLE_TERMINUS_SLEEP=1", "ENABLE_ROMAN_CLOCK_SLEEP=0", "ENABLE_HAIKU_CLOCK=0"],
        None,
    ),
    (
        "timed_override_off",
        ["ENABLE_TIMED_SLEEP_REFRESH=0"],
        None,
    ),
    (
        "image_sleep_off_exts",
        ["ENABLE_IMAGE_SLEEP=0"],
        None,
    ),
]


def test_frozen_pre_packet03_feature_flags_hash():
    assert hashlib.sha256(LEGACY_FLAGS.read_bytes()).hexdigest() == LEGACY_FLAGS_SHA256


@pytest.mark.parametrize("name,defines,error", DIFF_CASES, ids=[item[0] for item in DIFF_CASES])
def test_legacy_and_generated_feature_flags_agree(tmp_path, name, defines, error):
    legacy_inc = legacy_include(tmp_path)
    if error:
        legacy = compile_header(tmp_path, legacy_inc, defines)
        current = compile_header(tmp_path, INCLUDE, defines)
        assert legacy.returncode != 0, name
        assert current.returncode != 0, name
        assert error in legacy.stderr
        assert error in current.stderr
        return
    legacy = preprocess_header(tmp_path, legacy_inc, defines)
    current = preprocess_header(tmp_path, INCLUDE, defines)
    assert legacy.returncode == 0, legacy.stderr
    assert current.returncode == 0, current.stderr
    legacy_map = feature_macro_map(defined_macros(legacy.stdout))
    current_map = feature_macro_map(defined_macros(current.stdout))
    assert {k: current_map.get(k) for k in legacy_map} == legacy_map


def test_every_constraint_rule_has_true_false_and_error_coverage():
    covered = " ".join(name for name, _defines, _error in DIFF_CASES)
    for rule in load_manifest().compile.constraints:
        target = rule.macro or (rule.macros[0] if rule.macros else None)
        assert target is not None
        token = target.replace("ENABLE_", "").lower()
        if token == "timed_sleep_refresh":
            token = "timed"
        elif token == "books_tab_ui":
            token = "books_tab"
        elif token == "haiku_clock":
            token = "haiku"
        elif token == "roman_clock_sleep":
            token = "roman"
        elif token == "remote_keyboard_input":
            token = "remote_keyboard"
        elif token == "koreader_sync":
            token = "koreader"
        elif token == "calibre_sync":
            token = "calibre"
        elif token == "opendyslexic_fonts":
            token = "opendyslexic"
        elif token == "guide_dots":
            token = "guide"
        elif token == "focus_reading":
            token = "focus"
        elif token == "per_book_settings":
            token = "per_book"
        elif token == "text_selection":
            token = "annotation_per_book"
        elif token == "annotations":
            token = "annotation"
        assert token in covered, f"missing coverage for {rule.rule_type} {target}"
        if rule.rule_type == "error_if_override":
            assert any(error and target in (error or "") for _name, _defines, error in DIFF_CASES), target
