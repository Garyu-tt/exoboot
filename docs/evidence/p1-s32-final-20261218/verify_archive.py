#!/usr/bin/env python3
"""Verify and manually extract the sealed S32 archive into a new directory."""
import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import stat
import tarfile

EXPECTED_ARCHIVE = "6ff8bc2dd6e50e684a4f7e64c94146b5ac22e8801ff99728df23f1b0aaf02eb6"
EXPECTED_COW = "4135eac2e9507f8182d97c1de485bbb38e4a081755f21d794e58de2e6a47b8f7"
COW = "cow/tmpfs/root.cow"
CHUNK = 4 * 1024 * 1024

def identity(s):
    return {k: getattr(s, k) for k in ("st_dev", "st_ino", "st_size", "st_mtime_ns", "st_ctime_ns")}

def digest(f):
    h = hashlib.sha256()
    size = 0
    while True:
        b = f.read(CHUNK)
        if not b:
            return size, h.hexdigest()
        size += len(b)
        h.update(b)

p = argparse.ArgumentParser()
p.add_argument("archive", type=Path)
p.add_argument("output", type=Path)
a = p.parse_args()
fd = os.open(a.archive, os.O_RDONLY | os.O_NOFOLLOW)
with os.fdopen(fd, "rb") as source:
    initial = os.fstat(source.fileno())
    assert stat.S_ISREG(initial.st_mode)
    size, sha = digest(source)
    assert (size, sha) == (285537, EXPECTED_ARCHIVE)
    source.seek(0)
    members = []
    seen = set()
    with tarfile.open(fileobj=source, mode="r:gz") as archive:
        for member in archive:
            name = PurePosixPath(member.name)
            assert member.type in (tarfile.REGTYPE, tarfile.AREGTYPE)
            assert not name.is_absolute() and str(name) == member.name
            assert name.parts and name.parts[0] in ("sample-32", "cow")
            assert all(re.fullmatch(r"[A-Za-z0-9._-]+", part) and part not in (".", "..")
                       and not part.endswith(".") for part in name.parts)
            assert member.name.casefold() not in seen
            seen.add(member.name.casefold())
            assert member.size >= 0
            members.append(member)
            assert len(members) <= 128 and sum(m.size for m in members) <= 140 * 1024**2
    assert len(members) == 43 and sum(m.size for m in members) == 135358287
    cows = [m for m in members if m.name == COW]
    assert len(cows) == 1 and cows[0].size == 134164480
    # Consume the complete gzip stream, including its CRC/trailer.
    source.seek(0)
    with gzip.GzipFile(fileobj=source, mode="rb") as gz:
        tar_bytes, tar_sha = digest(gz)
    assert tar_bytes <= 140 * 1024**2
    a.output.mkdir(mode=0o700, exist_ok=False)
    source.seek(0)
    records = []
    with tarfile.open(fileobj=source, mode="r:gz") as archive:
        for member in members:
            target = a.output.joinpath(*PurePosixPath(member.name).parts)
            target.parent.mkdir(parents=True, exist_ok=True)
            fd_out = os.open(target, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600)
            h = hashlib.sha256()
            written = 0
            with archive.extractfile(member) as original, os.fdopen(fd_out, "wb") as copied:
                while True:
                    b = original.read(CHUNK)
                    if not b:
                        break
                    copied.write(b)
                    written += len(b)
                    h.update(b)
                copied.flush()
                os.fsync(copied.fileno())
            assert written == member.size
            fd_copy = os.open(target, os.O_RDONLY | os.O_NOFOLLOW)
            with os.fdopen(fd_copy, "rb") as copied:
                readback_size, readback_sha = digest(copied)
            assert (readback_size, readback_sha) == (written, h.hexdigest())
            if member.name == COW:
                assert readback_sha == EXPECTED_COW
            records.append({"path": member.name, "bytes": written, "sha256": readback_sha})
    source.seek(0)
    assert digest(source) == (size, sha)
    assert identity(initial) == identity(os.fstat(source.fileno()))

receipt = {"schema": "exoboot-s32-archive-verification-v1", "archive": str(a.archive),
           "archive_bytes": size, "archive_sha256": sha, "archive_unchanged": True,
           "archive_identity": identity(initial), "gzip_crc_verified": True,
           "uncompressed_tar_bytes": tar_bytes, "uncompressed_tar_sha256": tar_sha,
           "regular_member_count": len(records), "member_total_bytes": sum(m["bytes"] for m in records),
           "extracted_directory": str(a.output), "all_files_readback_verified": True,
           "cow_bytes": 134164480, "cow_sha256": EXPECTED_COW, "files": records}
with (a.output / "verification.json").open("x") as f:
    json.dump(receipt, f, indent=2)
    f.write("\n")
print(json.dumps({k: receipt[k] for k in ("extracted_directory", "regular_member_count", "member_total_bytes",
                                         "all_files_readback_verified", "cow_bytes", "cow_sha256")}))
