#!/usr/bin/env python3
"""Verify a sealed SFTP package, bounded-expand it, and publish without overwrite."""
import argparse
import datetime
import gzip
import hashlib
import json
import os
from pathlib import Path
import stat
import subprocess
import sys
import time

BOUND = 3221225472
RAW_SHA = "32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202"
CHUNK = 1024 * 1024

def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()

def save(path, data):
    with path.open("x", encoding="utf-8", newline="\n") as f:
        json.dump(data, f, indent=2)
        f.write("\n")

def identity(st):
    # Python 3.14 Windows path stat reports ctime as creation time, while
    # fstat reports it as change time. The observed descriptor and path agree
    # on volume/file ID, mode, size, write time and explicit birthtime.
    keys = ("st_dev", "st_ino", "st_mode", "st_size", "st_mtime_ns")
    keys += ("st_birthtime_ns",) if os.name == "nt" else ("st_ctime_ns",)
    return {key: getattr(st, key) for key in keys}

def stable_regular(path):
    st = path.stat(follow_symlinks=False)
    if not stat.S_ISREG(st.st_mode) or getattr(st, "st_file_attributes", 0) & 0x400:
        raise RuntimeError("Not a regular non-reparse file: " + str(path))
    return identity(st)

def verify(path, size, expected):
    before = stable_regular(path)
    if before["st_size"] != size:
        raise RuntimeError("File length mismatch: " + str(path))
    h = hashlib.sha256()
    with path.open("rb") as stream:
        if identity(os.fstat(stream.fileno())) != before:
            raise RuntimeError("File changed while opening")
        while block := stream.read(CHUNK):
            h.update(block)
        if identity(os.fstat(stream.fileno())) != before:
            raise RuntimeError("File changed while hashing")
    if stable_regular(path) != before or h.hexdigest() != expected:
        raise RuntimeError("File identity/SHA mismatch: " + str(path))
    return {"file": str(path), "bytes": size, "sha256": h.hexdigest(), "identity": before}

def rename_new(source, target):
    if target.exists():
        raise FileExistsError(target)
    # Windows rename refuses an existing target; no replace/overwrite primitive.
    os.rename(source, target)

def worker(directory, manifest_sha, manifest_bytes):
    begin = time.monotonic()
    program_path = Path(__file__).resolve()
    program_identity = stable_regular(program_path)
    program_sha = hashlib.sha256(program_path.read_bytes()).hexdigest()
    program_final = program_path.with_name("receive_windows_v2.py")
    if program_final.exists():
        raise FileExistsError(program_final)
    manifest_path = directory / "delivery-receipt.json.partial"
    checked_manifest = verify(manifest_path, manifest_bytes, manifest_sha)
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    if manifest["schema"] != "p1-stock-desktop-delivery-v1" or \
       manifest["raw_image"] != {"name": "ubuntu-desktop.ext4", "bytes": BOUND, "sha256": RAW_SHA}:
        raise RuntimeError("Unrecognized manifest or image bound")
    expected_names = {"ubuntu-desktop.ext4.gz", "vmlinuz-6.8.0-151-generic",
                      "initrd.img-6.8.0-151-generic", "README.md", "receive_windows.py"}
    if {x["name"] for x in manifest["artifacts"]} != expected_names or len(manifest["artifacts"]) != len(expected_names):
        raise RuntimeError("Unexpected artifact set")
    checked = []
    for item in manifest["artifacts"]:
        final = directory / item["name"]
        if final.exists():
            raise FileExistsError(final)
        checked.append(verify(directory / (item["name"] + ".partial"), item["bytes"], item["sha256"]))
    archive = directory / "ubuntu-desktop.ext4.gz.partial"
    archive_identity = next(x["identity"] for x in checked if x["file"] == str(archive))
    raw_partial = directory / "ubuntu-desktop.ext4.partial"
    raw_final = directory / "ubuntu-desktop.ext4"
    if raw_final.exists():
        raise FileExistsError(raw_final)
    h = hashlib.sha256()
    count = 0
    with archive.open("rb") as archive_stream, raw_partial.open("xb") as output:
        if identity(os.fstat(archive_stream.fileno())) != archive_identity:
            raise RuntimeError("Archive changed after verification")
        with gzip.GzipFile(fileobj=archive_stream, mode="rb") as uncompressed:
            while True:
                block = uncompressed.read(min(CHUNK, BOUND - count + 1))
                if not block:
                    break
                if count + len(block) > BOUND:
                    raise RuntimeError("Expanded image exceeded the exact bound")
                output.write(block)
                h.update(block)
                count += len(block)
        output.flush()
        os.fsync(output.fileno())
        if identity(os.fstat(archive_stream.fileno())) != archive_identity:
            raise RuntimeError("Archive changed during expansion")
    if stable_regular(archive) != archive_identity or (count, h.hexdigest()) != (BOUND, RAW_SHA):
        raise RuntimeError("Raw image or archive identity mismatch")
    # Re-read the actual written file before committing its name.
    written = verify(raw_partial, BOUND, RAW_SHA)
    for item in checked:
        source = Path(item["file"])
        if stable_regular(source) != item["identity"]:
            raise RuntimeError("Artifact changed before commit: " + str(source))
    if stable_regular(manifest_path) != checked_manifest["identity"]:
        raise RuntimeError("Manifest changed before commit")
    rename_new(raw_partial, raw_final)
    for item in manifest["artifacts"]:
        rename_new(directory / (item["name"] + ".partial"), directory / item["name"])
    rename_new(manifest_path, directory / "delivery-receipt.json")
    verified_program = verify(program_path, program_identity["st_size"], program_sha)
    rename_new(program_path, program_final)
    result = {"schema": "p1-stock-desktop-receiver-v1", "status": "VERIFIED_DELIVERY_ONLY",
              "end_utc": now(), "elapsed_seconds": time.monotonic() - begin,
              "directory": str(directory), "manifest": checked_manifest,
              "transferred_artifacts": checked, "raw_image": {**written, "file": str(raw_final)},
              "decompression_bound": BOUND, "source_sha_matches": True,
              "written_file_reread_sha_matches": True, "no_overwrite": True,
              "atomic_rename_per_file": True, "physical_operations": False,
              "physical_boot_acceptance": False,
              "verification_program": {**verified_program, "file": str(program_final)},
              "identity_policy": "Windows volume/file ID, mode, size, mtime and explicit birthtime; ctime path/fd semantics differ",
              "prior_failure_preserved": "receiver-supervisor-result.json: exit 1 before decompression due path/fd ctime mismatch"}
    save(directory / "receiver-v2-result.json", result)
    print(json.dumps(result), flush=True)

def supervise(args):
    directory = args.directory.resolve()
    command = [sys.executable, str(Path(__file__).resolve()), "--worker", "--directory", str(directory),
               "--manifest-sha", args.manifest_sha, "--manifest-bytes", str(args.manifest_bytes)]
    record = {"start_utc": now(), "command": command, "wall_bound_seconds": 1800,
              "supervisor_pid": os.getpid()}
    begin = time.monotonic()
    with (directory / "receiver-v2.stdout").open("xb") as stdout, \
         (directory / "receiver-v2.stderr").open("xb") as stderr:
        child = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=stdout, stderr=stderr)
        record["child_pid"] = child.pid
        save(directory / "receiver-v2-started.json", record)
        try:
            record["exit_code"] = child.wait(timeout=1800)
            record["timed_out"] = False
        except subprocess.TimeoutExpired:
            record["timed_out"] = True
            child.kill()
            record["exit_code"] = child.wait(timeout=15)
    record.update(end_utc=now(), elapsed_seconds=time.monotonic() - begin)
    save(directory / "receiver-v2-supervisor-result.json", record)
    print(json.dumps(record), flush=True)
    return 0 if record["exit_code"] == 0 and not record["timed_out"] else 1

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--worker", action="store_true")
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--manifest-sha", required=True)
    parser.add_argument("--manifest-bytes", required=True, type=int)
    args = parser.parse_args()
    if len(args.manifest_sha) != 64 or not 0 < args.manifest_bytes <= 1024 * 1024:
        raise ValueError("Invalid manifest identity")
    if args.worker:
        worker(args.directory.resolve(), args.manifest_sha, args.manifest_bytes)
        return 0
    return supervise(args)

if __name__ == "__main__":
    raise SystemExit(main())
