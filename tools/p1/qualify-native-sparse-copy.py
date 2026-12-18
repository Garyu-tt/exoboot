#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Qualify the original ARM64 dd with its existing private native libc.

Exercise holes at the beginning/middle/end and a partial last block. No guest
image or physical interface is opened. Scratch must be a fresh Linux tmpfs path.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess


def sha(data):
    return hashlib.sha256(data).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runtime", type=Path, required=True)
    parser.add_argument("--native-runtime", type=Path, required=True)
    parser.add_argument("--qemu", type=Path, required=True)
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    scratch = args.scratch.resolve()
    if scratch.parent != Path("/dev/shm") or not scratch.name.startswith("p1-native-sparse-"):
        raise ValueError("use a new task-specific directory directly inside /dev/shm")
    scratch.mkdir(exist_ok=False, mode=0o700)
    args.output.mkdir(exist_ok=False)
    manifest = json.loads((args.runtime / "MANIFEST.json").read_text())
    binary = args.runtime / manifest["binary"]["path"]
    if sha(binary.read_bytes()) != manifest["binary"]["sha256"]:
        raise ValueError("native binary checksum mismatch")
    library = args.native_runtime / "lib"
    for name, record in manifest["existing_native_libraries"].items():
        data = (library / name).read_bytes()
        if (len(data), sha(data)) != (record["bytes"], record["sha256"]):
            raise ValueError("private loader/libc checksum mismatch")
    prefix = [str(args.qemu), "-cpu", "cortex-a57",
              str(library / "ld-linux-aarch64.so.1"), "--inhibit-cache",
              "--library-path", str(library), str(binary)]
    version = subprocess.run(prefix + ["--version"], capture_output=True, timeout=20)
    (args.output / "version.stdout").write_bytes(version.stdout)
    (args.output / "version.stderr").write_bytes(version.stderr)
    if version.returncode or b"dd (coreutils) 8.32" not in version.stdout:
        raise ValueError("native dd loader/version control failed")
    mixed = bytearray(2 * 1024 * 1024 + 17)
    mixed[65536:65536 + 4096] = bytes(range(256)) * 16
    marker = b"unchanged-guest-image-v1"
    mixed[1024 * 1024 + 3:1024 * 1024 + 3 + len(marker)] = marker
    fixtures = (("mixed", bytes(mixed)), ("all-zero", bytes(1024 * 1024 + 7)),
                ("small", bytes(range(123))))
    results = []
    for name, data in fixtures:
        target = scratch / (name + ".raw")
        argv = prefix + ["bs=65536", "iflag=fullblock", "conv=sparse",
                         "status=none", "of=" + str(target)]
        child = subprocess.run(argv, input=data, capture_output=True, timeout=20)
        (args.output / (name + ".stdout")).write_bytes(child.stdout)
        (args.output / (name + ".stderr")).write_bytes(child.stderr)
        if child.returncode or child.stdout or child.stderr:
            raise ValueError("native sparse copy control failed")
        actual = target.read_bytes()
        info = target.stat()
        if actual != data or info.st_size != len(data):
            raise ValueError("native sparse copy changed content or trailing-zero length")
        if name in ("mixed", "all-zero") and info.st_blocks * 512 >= len(data) // 4:
            raise ValueError("native sparse copy did not preserve holes on tmpfs")
        results.append({"name": name, "argv": argv, "bytes": len(data),
                        "sha256": sha(data), "allocated_bytes": info.st_blocks * 512,
                        "exit_code": child.returncode})
    receipt = {"schema": "p1-original-native-sparse-copy-control-v1",
               "recipe_sha256": sha(Path(__file__).read_bytes()),
               "manifest_sha256": sha((args.runtime / "MANIFEST.json").read_bytes()),
               "qemu_sha256": sha(args.qemu.read_bytes()),
               "version_sha256": sha(version.stdout), "results": results,
               "scope": "original ARM64 GNU dd and private libc on QEMU Cortex-A57 and tmpfs",
               "physical_test": False, "stock_disk_copied": False}
    (args.output / "result.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps(receipt), flush=True)


if __name__ == "__main__":
    main()
