#!/usr/bin/env python3
"""Package a reviewed Git tree and already-built Windows artifacts; never build.

Source is read from Git objects, not arbitrary untracked workspace files.
All archive timestamps and file modes are explicit. No credentials, private
Windows receipts or SDK binaries are discovered or included by this script.
"""
import argparse
import hashlib
import io
import json
from pathlib import Path, PurePosixPath
import re
import stat
import subprocess
import tarfile
import zipfile

FIXED_DATE = (2026, 12, 17, 0, 0, 0)
EXPECTED = {
    "ExobootCompanion.exe": (1815552, "a5970906c32d54bea02f9023ad9d1034d3aa738e9228ad79d50afa2960740f8e"),
    "ExobootConnect.exe": (1470976, "62380bf3ebe7fb4f4741b85cd971d5c9ea2f17a16622b4f9b8ada2acf1f1f502"),
}
GATES = {
    "tools/exoboot/connect/review/R20_CONNECT.json": "8b87cc5abe8eba4b382489a220a612cca4e0bea8f045139f7bb00e2fd0177244",
    "tools/exoboot/companion/review/R20.json": "5071c46fb6ffc363272bbae8c14d90834a62ec1f3506936dcd7ac768196c444b",
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def add(entries, name, value):
    require(name not in entries, "Duplicate archive destination: " + name)
    require(name and not PurePosixPath(name).is_absolute() and
            ".." not in PurePosixPath(name).parts and "\\" not in name and ":" not in name,
            "Unsafe Windows archive path: " + name)
    entries[name] = value


def verify_built_source(source):
    """Bind these fixed binaries to every frozen compiler/resource input.

    Later documentation and QA receipts can be added without changing a build.
    Every file in either reviewed source freeze must remain byte-exact.
    """
    for path, digest in GATES.items():
        raw = source[path][0]
        require(sha(raw) == digest, "R03 build gate changed: " + path)
        gate = json.loads(raw)
        frozen = source[gate["freeze"]["path"]][0]
        require(sha(frozen) == gate["freeze"]["sha256"], "Changed source freeze: " + path)
        freeze = json.loads(frozen)
        files = gate.get("files", freeze["files"])
        for name, expected in files.items():
            data = source[name][0]
            require(len(data) == expected["bytes"] and sha(data) == expected["sha256"], "Changed build input: " + name)
        for review in gate["reviews"]:
            require(sha(source[review["path"]][0]) == review["sha256"], "Changed review: " + review["path"])


def verify_git_tree(repo, tree, source):
    raw = subprocess.check_output(["git", "ls-tree", "-rz", "--full-tree", tree], cwd=repo)
    records = {}
    for item in raw.split(b"\0"):
        if not item:
            continue
        meta, name = item.split(b"\t", 1)
        mode, kind, blob = meta.decode().split()
        require(kind == "blob" and mode in ("100644", "100755"), "Unsupported Git entry")
        records[name.decode()] = (int(mode, 8) & 0o777, blob)
    require(source.keys() == records.keys(), "Archive file set differs from the complete Git tree")
    for name, (data, mode) in source.items():
        blob = hashlib.sha1(b"blob " + str(len(data)).encode() + b"\0" + data).hexdigest()
        require(records[name] == (mode, blob), "Archive mode or blob differs from Git: " + name)


def write_archive(path, entries):
    require(not path.exists(), "Refusing to replace a previous delivery: " + str(path))
    with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, (data, mode) in sorted(entries.items()):
            info = zipfile.ZipInfo(name, FIXED_DATE)
            info.create_system = 3
            info.external_attr = (stat.S_IFREG | mode) << 16
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, data)
    with zipfile.ZipFile(path) as archive:
        require(archive.testzip() is None, "Archive CRC failed")
        require(len(archive.infolist()) == len(entries), "Archive entry count changed")
    return {"filename": path.name, "bytes": path.stat().st_size,
            "sha256": sha(path.read_bytes()), "entries": len(entries)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, required=True)
    parser.add_argument("--tree", required=True)
    parser.add_argument("--commit", required=True, help="Published commit, recorded as provenance")
    parser.add_argument("--pr", required=True)
    parser.add_argument("--artifacts", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--start-guide", type=Path, required=True)
    parser.add_argument("--delivery-guide", type=Path, required=True)
    args = parser.parse_args()
    require(all(re.fullmatch(r"[0-9a-f]{40}", value) for value in (args.tree, args.commit)),
            "Full canonical Git SHA-1 IDs are required")
    tree = subprocess.check_output(["git", "rev-parse", args.tree + "^{tree}"], cwd=args.repo, text=True).strip()
    require(tree == args.tree, "Tree ID mismatch")
    published_tree = subprocess.check_output(["git", "rev-parse", args.commit + "^{commit}^{tree}"], cwd=args.repo, text=True).strip()
    require(published_tree == tree, "Published commit does not identify the packaged tree")
    raw = subprocess.check_output(["git", "-c", "tar.umask=0022", "archive", "--format=tar", tree], cwd=args.repo)
    source = {}
    with tarfile.open(fileobj=io.BytesIO(raw)) as archive:
        for member in archive:
            if member.isdir():
                continue
            require(member.isfile() and member.mode in (0o644, 0o755), "Unsupported file: " + member.name)
            add(source, member.name, (archive.extractfile(member).read(), member.mode))
    verify_git_tree(args.repo, tree, source)
    verify_built_source(source)
    args.output.mkdir(parents=True, exist_ok=True)
    source_map = json.dumps({"repository": "Garyu-tt/exoboot", "commit": args.commit,
        "tree": tree, "review_pr": args.pr, "files_in_git_tree": len(source),
        "source_prefix": "exoboot/", "hardware_qualification": False}, indent=2).encode() + b"\n"
    start, delivery = args.start_guide.read_bytes(), args.delivery_guide.read_bytes()
    src_entries = {}
    for name, value in source.items():
        add(src_entries, "exoboot/" + name, value)
    win_entries = {}
    for name, (size, digest) in EXPECTED.items():
        data = (args.artifacts / name).read_bytes()
        require(len(data) == size and sha(data) == digest, "Built EXE differs: " + name)
        add(win_entries, name, (data, 0o755))
    for name, value in source.items():
        if name.startswith("design/exoboot-ui-r03/licenses/"):
            add(win_entries, "licenses/" + name.split("/licenses/", 1)[1], value)
        elif name.startswith("design/exoboot-ui-r03/review/") and name.endswith((".md", ".json", ".log", ".png")):
            add(win_entries, "validation/" + name.split("/review/", 1)[1], value)
        elif name.startswith("tools/exoboot/companion/docs/") and name.endswith(".md"):
            add(win_entries, "companion/docs/" + name.split("/docs/", 1)[1], value)
        elif name in ("tools/exoboot/connect/README.md", "tools/exoboot/connect/LIMITATIONS.md"):
            add(win_entries, "connect/" + name.rsplit("/", 1)[1], value)
    for entries in (win_entries, src_entries):
        for name, data in (("SOURCE-MAP.json", source_map), ("START-HERE-RU.md", start),
                           ("Exoboot-Visual-R03-Delivery.md", delivery)):
            add(entries, name, (data, 0o644))
    checksums = "".join(sha(value[0]) + "  " + name + "\n" for name, value in sorted(win_entries.items()))
    add(win_entries, "SHA256SUMS.txt", (checksums.encode(), 0o644))
    results = [write_archive(args.output / "Exoboot-Visual-R03-Windows-x64.zip", win_entries),
               write_archive(args.output / "Exoboot-Visual-R03-Source.zip", src_entries)]
    receipt = {"tree": tree, "commit": args.commit, "review_pr": args.pr, "archives": results}
    (args.output / "delivery-state.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps(receipt, indent=2))


if __name__ == "__main__":
    main()
