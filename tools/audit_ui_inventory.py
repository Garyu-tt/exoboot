#!/usr/bin/env python3
"""Static UI call-site inventory; no claims about runtime reachability."""
import json
import re
from pathlib import Path
from collections import Counter
ROOT = Path(__file__).resolve().parents[1]
FRONT = ROOT / "nyx/nyx_gui/frontend"
PATTERN = re.compile(r"\b(lv_(?:btn|btnm|sw|slider|ddlist|roller|tabview|mbox|win|cb|list|ta|bar)_create|lv_tabview_add_tab|exo_ui_row|exo_ui_window_row|exo_create_detail_window|exo_toggle_create|exo_modal_create)\s*\(")
MASK = re.compile(r"""//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'""")
def inventory():
    sites = []
    for file in sorted(FRONT.rglob("*.c")):
        source = file.read_text(encoding="utf-8")
        masked = MASK.sub(lambda m: "".join("\n" if c=="\n" else " " for c in m.group()), source)
        for match in PATTERN.finditer(masked):
            line = masked.count("\n", 0, match.start()) + 1
            prefix = masked[masked.rfind("\n", 0, match.start())+1:match.start()].strip()
            if prefix in ("lv_obj_t *", "static lv_obj_t *"):
                continue
            sites.append({"file": file.relative_to(ROOT).as_posix(), "line": line, "kind": match.group(1)})
    registry = FRONT / "registry/setup_settings.inc"
    settings = []
    if registry.exists():
        for match in re.finditer(r'\[(SET_\w+)\]\s*=\s*\{\s*"([^"]+)",\s*"([^"]+)",\s*"[^"]*",\s*(SETUP_\w+),\s*(\d+),\s*(SETUP_\w+),', registry.read_text()):
            key, ident, label, section, row, kind = match.groups()
            settings.append({"key": key, "id": ident, "label": label, "section": section, "row": int(row), "kind": kind})
    return {"schema": 2, "scope": "static call sites; dynamic instances and reachability not inferred", "counts": dict(Counter(x["kind"] for x in sites)), "sites": sites, "settings": settings}
if __name__ == "__main__":
    print(json.dumps(inventory(), indent=2))
