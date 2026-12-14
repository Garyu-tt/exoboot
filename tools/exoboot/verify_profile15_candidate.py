#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Verify a local Profile15 build-only ZIP against trusted workflow metadata."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import re
from zipfile import BadZipFile, ZipFile

IMAGE = "output/nyx.bin"
IMAGE_SUM = "output/PROFILE15_SHA256SUMS"
INFO = "output/PROFILE15_BUILD_INFO.txt"
RECEIPT_SUM = "output/PROFILE15_RECEIPT_SHA256SUMS"
LINK_MAP = "build/nyx/nyx.map"
LIMITS = {IMAGE: 1024 * 1024, IMAGE_SUM: 1024, INFO: 4096,
          RECEIPT_SUM: 4096, LINK_MAP: 8 * 1024 * 1024}
ARCHIVE_LIMIT = 4 * 1024 * 1024
VARIANTS = ("native-v4", "native-fixed128")
SHA256 = re.compile(r"[0-9a-f]{64}")
COMMIT = re.compile(r"[0-9a-f]{40}")
NUMBER = re.compile(r"[1-9][0-9]*")
BINDS = {INFO, IMAGE_SUM, LINK_MAP}


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def unique_map(lines, pattern, field):
    values = {}
    for line in lines:
        match = pattern.fullmatch(line)
        if not match:
            raise ValueError(f"invalid {field} entry")
        key, value = match.group("key"), match.group("value")
        if key in values:
            raise ValueError(f"duplicate {field} entry")
        values[key] = value
    return values


def checksums(data):
    return unique_map(data.decode("ascii").splitlines(),
                      re.compile(r"(?P<value>[0-9a-f]{64})  (?P<key>[^\s]+)"),
                      "checksum")


def verify(path, *, archive_sha, variant, head, checkout, run, attempt):
    if not SHA256.fullmatch(archive_sha):
        raise ValueError("expected archive SHA-256 must be lowercase hex")
    if not COMMIT.fullmatch(head) or not COMMIT.fullmatch(checkout):
        raise ValueError("expected head and checkout must be full commit IDs")
    if variant not in VARIANTS or not NUMBER.fullmatch(run) or not NUMBER.fullmatch(attempt):
        raise ValueError("invalid expected variant or workflow run/attempt")
    with path.open("rb") as stream:
        archive = stream.read(ARCHIVE_LIMIT + 1)
    if len(archive) > ARCHIVE_LIMIT:
        raise ValueError("archive exceeds the build-only ZIP limit")
    if sha256(archive) != archive_sha:
        raise ValueError("archive SHA-256 mismatch")

    with ZipFile(io.BytesIO(archive)) as zipped:
        entries = zipped.infolist()
        if len(entries) != len(LIMITS) or {item.filename for item in entries} != LIMITS.keys():
            raise ValueError("archive members must match the five build-only files exactly")
        for item in entries:
            if not 0 < item.file_size <= LIMITS[item.filename] or item.flag_bits & 1:
                raise ValueError("invalid build-only member size or encryption")
        files = {name: zipped.read(name) for name in LIMITS}

    receipt = checksums(files[RECEIPT_SUM])
    if receipt.keys() != BINDS or any(sha256(files[name]) != digest for name, digest in receipt.items()):
        raise ValueError("receipt checksum mismatch")
    image_sha = sha256(files[IMAGE])
    if checksums(files[IMAGE_SUM]) != {IMAGE: image_sha}:
        raise ValueError("Nyx checksum mismatch")

    values = unique_map(files[INFO].decode("ascii").splitlines(),
                        re.compile(r"(?P<key>[a-z0-9_]+)=(?P<value>[A-Za-z0-9-]+)"),
                        "build receipt")
    expected = {
        "source_commit": checkout, "pr_head_commit": head,
        "workflow_run": run, "run_attempt": attempt, "profile": "15",
        "variant": variant, "qualification": "lab-build-only", "physical_switch": "not-run",
        "nyx_bytes": str(len(files[IMAGE])), "nyx_sha256": image_sha,
        "link_map_sha256": sha256(files[LINK_MAP]),
    }
    if values.keys() != expected.keys():
        raise ValueError("build receipt field set mismatch")
    for key, value in expected.items():
        if values[key] != value:
            raise ValueError(f"build receipt mismatch: {key}")
    # An integrity result cannot qualify device execution or authorize installation.
    return expected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--archive-sha", required=True)
    parser.add_argument("--variant", required=True, choices=VARIANTS)
    parser.add_argument("--head", required=True)
    parser.add_argument("--checkout", required=True)
    parser.add_argument("--run", required=True)
    parser.add_argument("--attempt", required=True)
    args = vars(parser.parse_args())
    path = args.pop("archive")
    try:
        report = verify(path, **args)
    except (BadZipFile, OSError, RuntimeError, ValueError) as error:
        parser.exit(1, f"Rejected Profile15 build-only artifact: {error}\n")
    print(json.dumps(report, sort_keys=True))


if __name__ == "__main__":
    main()
