from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SETTINGS_HTML = ROOT / "src" / "network" / "html" / "SettingsPage.html"
FILES_HTML = ROOT / "src" / "network" / "html" / "FilesPage.html"


def test_sink1_inline_handler_concatenation():
    """Sink 1: Pin buttons must not open inline handlers via string concatenation."""
    text = SETTINGS_HTML.read_text(encoding="utf-8")
    assert not re.search(r'onclick="\'\s*\+', text)


def test_sink2_wifi_inline_onclick():
    """Sink 2: Wi-Fi scan buttons must not place SSIDs in inline onclick handler strings."""
    text = SETTINGS_HTML.read_text(encoding="utf-8")
    assert not re.search(r'onclick="[A-Za-z]+\(\\\'', text)


def test_sink1_pin_json_stringify():
    """Sink 1: Pin buttons must not use JSON.stringify inside inline onclick attributes."""
    text = SETTINGS_HTML.read_text(encoding="utf-8")
    assert "JSON.stringify(img.path)" not in text
    assert "JSON.stringify(b.path)" not in text


def test_sink3_epub_image_name_templates():
    """Sink 3: EPUB image picker template literals must escape img.name."""
    text = FILES_HTML.read_text(encoding="utf-8")
    assert "${img.name}" not in text


def test_sink3_epub_conversion_log_names():
    """Sink 3: EPUB conversion log calls must escape file name and path."""
    text = FILES_HTML.read_text(encoding="utf-8")
    assert "<strong>${file.name}</strong>" not in text
    assert "${path.split('/').pop()}, using original" not in text
