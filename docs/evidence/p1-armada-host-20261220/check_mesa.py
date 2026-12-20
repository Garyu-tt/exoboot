"""Read the pinned source snapshot and compare scalar metadata. No patch application."""
from pathlib import Path
import csv
import hashlib
import re
import sys

PIN = "8c71a6a5cefb5712406d1298152187daef892104"
SWITCH = Path("devices/nintendo-switch/packages/mesa")
BASE = Path("packages/mesa")
ORIGIN = "https://gitlab.freedesktop.org/mojyack/mesa/-/commit/"
BLOB = "https://github.com/ETCHDEV/armada/blob/" + PIN + "/"
COMMON_DIGEST = "bb4332d9cf03d6c5bf1b79ca3db8fab344140cdbdae5c0a3c6c8d06ee431fc19"
SWITCH_DIGEST = "57dc6627dc6ed882494b743fa75c5be5516ac121201be0d07b0e38d28ed0cf70"


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def series(base, expected):
    paths = sorted((base / "patches").glob("*.patch"))
    lines = "".join(f"{sha(p.read_bytes())}  {p.name}\n" for p in paths)
    require(sha(lines.encode("ascii")) == expected, f"patch set changed: {base}")
    return paths


def scan(root):
    common = series(root / BASE, COMMON_DIGEST)
    device = series(root / SWITCH, SWITCH_DIGEST)
    require(len(common) == 29 and len(device) == 64, "unexpected patch count")
    staged = sorted(common + device, key=lambda p: p.name)
    require(len({p.name for p in staged}) == len(staged), "staging collision")
    require(staged[29:] == device, "unexpected order")
    meta = (root / SWITCH / "PATCHES.md").read_text(encoding="utf-8")
    entries = re.findall(r"^- `patches/(\S+\.patch)`\n  source: (\S+)$", meta, re.M)
    require([p.name for p in device] == [e[0] for e in entries], "source list differs")
    blobs, gaps, rows = {}, [], []
    repeated = touched = hunks_total = 0
    for rpm, (p, (_, ref)) in enumerate(zip(device, entries), 9030):
        data = p.read_bytes()
        text = data.decode("utf-8")
        commit = text.splitlines()[0].split()[1]
        require(re.fullmatch("[0-9a-f]{40}", commit) and ref == ORIGIN + commit, p.name)
        number = p.name[:4]
        changed = re.findall(r"^diff --git a/(.+?) b/\1\n(?:new file mode \d+\n)?"
                             r"index ([0-9a-f]+)\.\.([0-9a-f]+)", text, re.M)
        require(len(changed) == text.count("\ndiff --git ") > 0, "diff headers: " + p.name)
        hunks = len(re.findall(r"^@@ -", text, re.M))
        require(hunks >= len(changed), "hunk count: " + p.name)
        hunks_total += hunks
        touched += len(changed)
        mismatch = []
        for path, old, new in changed:
            if path in blobs:
                other, prev = blobs[path]
                repeated += 1
                if not (old.startswith(prev) or prev.startswith(old)):
                    gaps.append((other, number, path.rsplit("/", 1)[-1]))
                    mismatch.append(f"{other} {path.rsplit('/', 1)[-1]} {prev}/{old}")
            blobs[path] = (number, new)
        rows.append(dict(id=number, rpm_c_order=str(rpm), paths=str(len(changed)),
                         hunks=str(hunks), index_gap=" | ".join(mismatch),
                         sha256=sha(data), origin=ref,
                         pinned_patch=BLOB + p.relative_to(root).as_posix()))
    require((touched, len(blobs), hunks_total, repeated) == (171, 75, 543, 96), "diff totals")
    require(gaps == [("1031", "1045", "nvc0_miptree.c"),
                     ("1045", "1048", "nvc0_surface.c"),
                     ("1048", "1072", "nvc0_surface.c")], "unexpected index gaps")
    return rows


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: python3 -IB check_mesa.py ARMADA_SOURCE_DIRECTORY")
    actual = scan(Path(sys.argv[1]))
    with Path(__file__).with_name("mesa.csv").open(newline="", encoding="utf-8") as f:
        listed = list(csv.DictReader(f))
    require(len(listed) == len(actual), "inventory length")
    for recorded, found in zip(listed, actual):
        require(recorded["lane"] and recorded["review"], "missing annotation")
        require(all(recorded[key] == value for key, value in found.items()), found["id"])
    print("PASS static inventory: 29 shared + 64 Switch, 75 paths, 543 hunks, "
          "93/96 matching adjacent index pairs. No compilation or runtime test.")
