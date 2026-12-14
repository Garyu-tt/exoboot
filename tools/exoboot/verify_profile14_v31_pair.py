#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Check a pinned Profile14 v3.1 build pair without extracting or running it."""

import argparse
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
import re
from zipfile import BadZipFile, ZipFile

NYX = "nyx-profile14-v31.build-only.bin"
LINK = "PROFILE14_CACHE_V3_LINK.txt"
PROVENANCE = "BUILD_INFO.txt"
SUMS = "SHA256SUMS"
NYX_BYTES = 629101
NYX_SHA = "5ad6c00fb6573f2f33cc361055aa2b0bae5abcf7a3ce731fff0068892da0ea6c"
RUNTIME_BYTES = 2097152
RUNTIME_SHA = "fc396a9f7adae01b340dcc32c765ae4bb3ac599532fc4bd2a507ca361226a90e"
# The upstream CI member keeps its historical v3 name; the digest defines v3.1.
RUNTIME_MEMBER = "linux-direct-runtime-cache-v3/linux-direct-elf4-cache-v3.bin"
RUNTIME_PATH = "skrillex/linux-direct-elf4-cache-v31.bin"
ZIP_LIMIT = 4 * 1024 * 1024
GIT_SHA = re.compile(r"[a-f0-9]{40}")
DIGEST = re.compile(r"[a-f0-9]{64}")
DECIMAL = re.compile(r"[1-9][0-9]*")
KEY_VALUE = re.compile(r"([a-z0-9_]+)=([a-zA-Z0-9._/-]+)")
CHECKSUM = re.compile(r"([a-f0-9]{64})  ([a-zA-Z0-9._-]+)")


def digest(data):
    return sha256(data).hexdigest()


def read_archive(path, expected):
    if not DIGEST.fullmatch(expected):
        raise ValueError("expected ZIP digest must be lowercase SHA-256")
    with path.open("rb") as source:
        contents = source.read(ZIP_LIMIT + 1)
    if len(contents) > ZIP_LIMIT:
        raise ValueError("ZIP exceeds limit for the pinned build pair")
    if digest(contents) != expected:
        raise ValueError("ZIP digest differs from the trusted Actions artifact")
    return ZipFile(BytesIO(contents))


def read_member(archive, name, maximum):
    matches = [item for item in archive.infolist() if item.filename == name]
    if len(matches) != 1:
        raise ValueError(f"missing or duplicate member: {name}")
    member = matches[0]
    if member.orig_filename != name or not 0 < member.file_size <= maximum or member.flag_bits & 1:
        raise ValueError(f"invalid size, name or type for member: {name}")
    return archive.read(member)


def strict_records(data, pattern, reverse=False):
    result = {}
    for row in data.decode("ascii").splitlines():
        match = pattern.fullmatch(row)
        if not match:
            raise ValueError("malformed build receipt")
        left, right = match.groups()
        key, value = (right, left) if reverse else (left, right)
        if key in result:
            raise ValueError("duplicate build receipt entry")
        result[key] = value
    return result


def verify(nyx_zip, runtime_zip, *, nyx_zip_sha, runtime_zip_sha, head, checkout, run, attempt):
    if not GIT_SHA.fullmatch(head) or not GIT_SHA.fullmatch(checkout):
        raise ValueError("expected Exoboot head and checkout must be full commit IDs")
    if not DECIMAL.fullmatch(run) or not DECIMAL.fullmatch(attempt):
        raise ValueError("expected Exoboot run and attempt must be positive integers")
    limits = {NYX: NYX_BYTES, LINK: 1024, PROVENANCE: 1024, SUMS: 1024}
    with read_archive(nyx_zip, nyx_zip_sha) as archive:
        names = archive.namelist()
        if len(names) != len(limits) or set(names) != limits.keys():
            raise ValueError("not the four-member Profile14 v3.1 build-only Nyx package")
        package = {name: read_member(archive, name, maximum) for name, maximum in limits.items()}
    expected_sums = {name: digest(package[name]) for name in (NYX, LINK, PROVENANCE)}
    if strict_records(package[SUMS], CHECKSUM, reverse=True) != expected_sums:
        raise ValueError("Nyx package manifest mismatch")
    if len(package[NYX]) != NYX_BYTES or expected_sums[NYX] != NYX_SHA:
        raise ValueError("Nyx bytes differ from the Profile14 v3.1 pin")

    proven = dict(source_commit=checkout, pr_head_commit=head, workflow_run=run,
                  run_attempt=attempt, profile="14", variant="cache-mmu-v3.1",
                  qualification="lab-build-only", physical_switch="not-run")
    if strict_records(package[PROVENANCE], KEY_VALUE) != proven:
        raise ValueError("Exoboot provenance or build-only qualification mismatch")
    expected_link = dict(management_version="3", runtime_path=RUNTIME_PATH,
                         runtime_sha256=RUNTIME_SHA, progress_phase_max="19", timeout_ms="600000",
                         fan_duty="235", thermal_limit_c="70", nyx_bytes=str(NYX_BYTES),
                         nyx_sha256=NYX_SHA)
    if strict_records(package[LINK], KEY_VALUE) != expected_link:
        raise ValueError("v3.1 link receipt does not match the exact pinned pair")

    with read_archive(runtime_zip, runtime_zip_sha) as archive:
        if len(archive.infolist()) > 32:
            raise ValueError("unexpected number of Skrillex archive members")
        runtime = read_member(archive, RUNTIME_MEMBER, RUNTIME_BYTES)
    if len(runtime) != RUNTIME_BYTES or digest(runtime) != RUNTIME_SHA:
        raise ValueError("Skrillex runtime differs from the Profile14 v3.1 pin")
    return dict(proven, nyx_sha256=NYX_SHA, runtime_sha256=RUNTIME_SHA,
                runtime_archive_member=RUNTIME_MEMBER)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("nyx_zip", type=Path)
    parser.add_argument("runtime_zip", type=Path)
    parser.add_argument("--nyx-zip-sha", required=True)
    parser.add_argument("--runtime-zip-sha", required=True)
    parser.add_argument("--head", required=True)
    parser.add_argument("--checkout", required=True)
    parser.add_argument("--run", required=True)
    parser.add_argument("--attempt", required=True)
    try:
        result = verify(**vars(parser.parse_args()))
    except (BadZipFile, OSError, ValueError, RuntimeError) as error:
        parser.exit(1, f"Rejected Profile14 v3.1 build pair: {error}\n")
    print(json.dumps(result, sort_keys=True))


if __name__ == "__main__":
    main()
