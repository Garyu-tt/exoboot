#!/usr/bin/env python3
"""Verify the selected peripheral index against a local Exoboot tree."""

import argparse
from collections import Counter
import csv
from functools import lru_cache
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys

BASE = Path(__file__).resolve().parent
REV = "d55e77ea49607690278cf5ed10bc3d7a241ccfd0"
BDK = "a41f3cf429e8b87097715389476111e9f582d277"
URL = "https://github.com/Garyu-tt/exoboot/blob/" + REV + "/"
G08 = "docs/evidence/p1-g08-native16-physical-20261220/"
ALIASES = {
    "KERNEL": "docs/evidence/p1-armada-host-20261220/KERNEL.md",
    "G08": G08 + "G08-CLIENT-1837.md",
    "START": G08 + "G08-START-1442.md",
}
AUDIO = re.compile(r"audio|sound|codec|i2s|ahub|alc56|rt56|speaker|alsa|(?:^|[/_])snd", re.I)


def require(ok, message):
    if not ok:
        raise ValueError(message)


def tree(repo):
    """Only ask for tree metadata. Never fetch missing Git objects."""
    raw = subprocess.check_output(
        ["git", "-C", str(repo), "ls-tree", "-zrt", REV],
        env=dict(os.environ, GIT_NO_LAZY_FETCH="1", GIT_NO_REPLACE_OBJECTS="1",
                 GIT_OPTIONAL_LOCKS="0", GIT_ALLOW_PROTOCOL=""),
    )
    files = {}
    for entry in raw.rstrip(b"\0").split(b"\0"):
        meta, name = entry.split(b"\t", 1)
        mode, kind, oid = meta.decode().split()
        require(mode != "160000", "unexpected gitlink")
        files[os.fsdecode(name)] = (mode, kind, oid)
    require(files.get("bdk") == ("040000", "tree", BDK), "unrecognised BDK tree")
    require(".gitmodules" not in files, "unexpected submodule metadata")
    paths = [p for p in files if p.startswith("bdk/") and p.endswith((".c", ".h"))]
    require(Counter(p[-1] for p in paths) == {"c": 155, "h": 210}, "C/H counts")
    require(not any(AUDIO.search(p) for p in paths), "review audio path match")
    return files


def license_notice(path, lines):
    text = " ".join(lines[:28])
    if path in ("bdk/power/max17050.c", "bdk/power/max17050.h"):
        require("either version 2" in text and "any later version" in text, path)
    else:
        require("version 2, as published by the Free Software Foundation" in text
                or "SPDX-License-Identifier: GPL-2.0-only" in text, path)


def verify(repo):
    files = tree(repo)
    links = []

    @lru_cache(maxsize=None)
    def source(path):
        item = files.get(path)
        require(item and item[0] in ("100644", "100755") and item[1] == "blob", path)
        local = repo / path
        require(local.resolve() == local and local.is_file(), path)
        content = local.read_bytes()
        header = b"blob %d\0" % len(content)
        require(hashlib.sha1(header + content).hexdigest() == item[2], "changed " + path)
        return content.decode("utf-8").splitlines()

    def cite(path, first, last=None):
        data = source(path)
        last = first if last is None else last
        require(0 < first <= last <= len(data) and data[first - 1].strip(),
                f"invalid range {path}:{first}-{last}")
        interval = f"L{first}" + (f"-L{last}" if last > first else "")
        return f"[{path}#{interval}]({URL}{path}#{interval})"

    includes = (s for s in source("bdk/bdk.h") if re.match(r"\s*#\s*include", s))
    require(not any(AUDIO.search(s) for s in includes), "review bdk.h audio include")
    readme = (BASE / "README.md").read_text(encoding="utf-8")
    require(REV in readme and BDK in readme, "README snapshot mismatch")
    refs = re.findall(r"`([^`\n:]+):(\d+)(?:-(\d+))?`", readme)
    for label, first, last in refs:
        path = ALIASES.get(label, label)
        links.append("* " + cite(path, int(first), int(last or first)))
    seen = set()
    selected = set()
    with (BASE / "api.tsv").open(encoding="utf-8", newline="") as stream:
        rows = list(csv.reader(stream, delimiter="\t"))
    require(rows[0] == ["interface", "source", "header", "named_entry_points"], "TSV header")
    for category, impl, header, names in rows[1:]:
        require(category and header.endswith(".h") and (impl == "-" or impl.endswith(".c")),
                "invalid API row")
        paths = ["bdk/" + f for f in (impl, header) if f != "-"]
        for path in paths:
            license_notice(path, source(path))
            selected.add(path)
        for token in names.split():
            name, *locations = token.split(":")
            require(re.fullmatch(r"[a-z]\w+", name) and name not in seen, "entry " + name)
            seen.add(name)
            require(len(locations) == len(paths), token)
            group = []
            for path, number in zip(paths, locations):
                n = int(number)
                group.append(cite(path, n))
                sample = "\n".join(source(path)[n - 1:n + 4])
                end = r"\{" if path.endswith(".c") or impl == "-" else ";"
                prefix = "static inline " if impl == "-" else "(?!static )"
                pattern = prefix + r"[\w *]+\b" + name + r"\s*\([^;{}]*\)\s*" + end
                require(re.match(pattern, sample), f"wrong symbol {path}:{n} {name}")
            links.append("* `" + name + "` " + " / ".join(group))
    totals = (len(rows) - 1, len(seen), sum(p.endswith(".c") for p in selected),
              sum(p.endswith(".h") for p in selected), len(refs))
    require(totals == (28, 59, 25, 25, 43), f"unexpected inventory {totals}")
    return links, totals


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, required=True)
    parser.add_argument("--links", action="store_true", help="print Markdown links")
    args = parser.parse_args()
    try:
        links, totals = verify(args.repo.resolve(strict=True))
    except (ValueError, OSError, subprocess.CalledProcessError, csv.Error) as ex:
        print("FAIL", ex, file=sys.stderr)
        return 1
    if args.links:
        print("\n".join(links))
    print("PASS %d rows, %d functions, %d C, %d H, %d document anchors" % totals,
          file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
