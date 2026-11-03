import re
from pathlib import Path
from typing import Any, Dict, List

ARRAY_RE = re.compile(
    r"constexpr const char\*\s+(kRequires\w+)\[\]\s*=\s*\{([^}]*)\}",
    re.S,
)
CATALOG_RE = re.compile(
    r"constexpr FeatureDescriptor kFeatureCatalog\[\] = \{(.+?)\n\};",
    re.S,
)
ROW_RE = re.compile(
    r'\{\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*([^,]+?)\s*,\s*([^,]+?)\s*,\s*([^,]+?)\s*,\s*([^,]+?)\s*,\s*([^}]+?)\s*\}',
    re.S,
)
STRING_RE = re.compile(r'"([^"]*)"')

LEGACY_CATALOG_SHA256 = "4334b6c2332208e212f22bdd24981cbc1d35b00c6766385b1905715800e82d27"
LEGACY_ORIGIN = (
    "Pre-Packet 03 hand-edited src/core/features/FeatureCatalog.cpp at commit 029f81a84 "
    "(including epub_gif from 86c43e11d and smart_network from 6268128cb)"
)


def _parse_string_list(body: str) -> List[str]:
    return STRING_RE.findall(body)


def parse_legacy_feature_catalog(path: Path) -> List[Dict[str, Any]]:
    text = path.read_text(encoding="utf-8")
    arrays = {name: _parse_string_list(body) for name, body in ARRAY_RE.findall(text)}
    match = CATALOG_RE.search(text)
    if match is None:
        raise ValueError(f"{path} missing kFeatureCatalog")
    entries: List[Dict[str, Any]] = []
    for row in ROW_RE.finditer(match.group(1)):
        key, label, enabled, all_ptr, _all_count, any_ptr, _any_count = row.groups()
        all_name = all_ptr.strip()
        any_name = any_ptr.strip()
        requires_all = [] if all_name == "nullptr" else arrays[all_name]
        requires_any = [] if any_name == "nullptr" else arrays[any_name]
        entries.append(
            {
                "key": key,
                "label": label,
                "enabled": " ".join(enabled.split()),
                "requires_all": requires_all,
                "requires_any": requires_any,
                "empty_requires_all_array": all_name != "nullptr" and requires_all == [],
            }
        )
    if not entries:
        raise ValueError(f"{path} produced no catalog rows")
    return entries


def catalog_core(entry: Dict[str, Any]) -> Dict[str, Any]:
    return {
        "key": entry["key"],
        "label": entry["label"],
        "enabled": entry["enabled"],
        "requires_all": list(entry["requires_all"]),
        "requires_any": list(entry["requires_any"]),
        "empty_requires_all_array": bool(entry["empty_requires_all_array"]),
    }
