#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Create a fresh ext4 file for VirtIO-blk tests. Never writes a block device."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import time
import uuid


def identity(path):
    return {"path": str(path), "bytes": path.stat().st_size,
            "sha256": hashlib.sha256(path.read_bytes()).hexdigest()}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("output", type=Path, help="new output directory")
    p.add_argument("--uuid", default="8f40a6a7-43c6-40df-8fe1-000000000001")
    p.add_argument("--epoch", type=int, default=1735689600)
    args = p.parse_args()
    fs_uuid = str(uuid.UUID(args.uuid))
    if args.epoch < 0 or args.epoch >= 1 << 31:
        p.error("epoch must fit the fixture timestamp range")
    tools = {}
    for name in ("mke2fs", "e2fsck", "debugfs"):
        path = shutil.which(name)
        if not path:
            p.error(name + " must already be installed")
        tools[name] = Path(path).resolve(strict=True)
    out = args.output.absolute()
    out.mkdir()
    source = out / "contents"
    source.mkdir()
    (source / "input.txt").write_bytes(b"197\n")
    (source / "identity.txt").write_text("P1 isolated ext4 fixture\nUUID=" + fs_uuid + "\n")
    for path in (source / "input.txt", source / "identity.txt", source):
        os.utime(path, (args.epoch, args.epoch))
    image = out / "virtio-block.ext4"
    with image.open("xb") as f:
        f.truncate(16 * 1024**2)
    env = os.environ.copy()
    env.update(E2FSPROGS_FAKE_TIME=str(args.epoch), SOURCE_DATE_EPOCH=str(args.epoch), LC_ALL="C")
    record = {"schema": "p1-ext4-fixture-v1", "physical_execution": False,
        "guest_execution": False, "uuid": fs_uuid, "epoch": args.epoch,
        "tools": {n: identity(v) for n, v in tools.items()}, "steps": [],
        "input": identity(source / "input.txt"),
        "expected_guest_result": {"expression": "input * 3 + 19", "bytes": "610\n",
            "sha256": hashlib.sha256(b"610\n").hexdigest()}}

    def run(name, command):
        start = time.monotonic()
        command = [str(x) for x in command]
        process = subprocess.run(command, env=env, stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)
        stdout, stderr = out / (name + ".stdout"), out / (name + ".stderr")
        stdout.write_bytes(process.stdout)
        stderr.write_bytes(process.stderr)
        record["steps"].append({"name": name, "command": command,
            "exit_code": process.returncode, "seconds": round(time.monotonic() - start, 3),
            "stdout": identity(stdout), "stderr": identity(stderr)})
        if process.returncode:
            raise RuntimeError(name + " failed")
        return process.stdout

    try:
        run("mkfs", [tools["mke2fs"], "-t", "ext4", "-F", "-q", "-b", "4096", "-I", "256",
            "-L", "P1BLOCK", "-U", fs_uuid, "-E", "lazy_itable_init=0,lazy_journal_init=0",
            "-d", source, image])
        run("fsck-before", [tools["e2fsck"], "-f", "-n", image])
        if run("read-before", [tools["debugfs"], "-R", "cat /input.txt", image]) != b"197\n":
            raise RuntimeError("initial file readback differs")
        record["image_before_guest"] = identity(image)
        record["result"] = "BUILD_ONLY_PASS"
    except Exception as error:
        record["result"] = "FAIL"
        record["error"] = repr(error)
    (out / "fixture.json").write_text(json.dumps(record, indent=2) + "\n")
    print(json.dumps(record, indent=2))
    return 0 if record["result"] == "BUILD_ONLY_PASS" else 1


if __name__ == "__main__":
    raise SystemExit(main())
