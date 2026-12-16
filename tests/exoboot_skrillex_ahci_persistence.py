#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Check a disposable bridge disk using a fresh guest with no ISO argument."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import tempfile


def require(condition, reason):
    if not condition:
        raise RuntimeError(reason)


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def run(source, disk, binary, native):
    command = ["qemu-aarch64", "-cpu", "cortex-a57", binary] if native else [binary]
    mode = ["native"] if native else []
    size = 64 * 1024 * 1024
    offset = 64 * 512
    marker = bytes((i * 37 + i // 512 + 11) % 256 for i in range(2048))
    require(source.is_file(), "Expected a regular ISO fixture")
    with source.open("rb") as stream:
        stream.seek(16 * 2048)
        sector = stream.read(2048)
    require(len(sector) == 2048 and sector[:7] == b"\x01CD001\x01",
            "Missing ISO 9660 primary volume descriptor")
    expected = marker + sector
    with tempfile.TemporaryDirectory(prefix="exo-bridge-") as tmp:
        image = Path(tmp) / "optical.iso"
        shutil.copyfile(source, image)
        image.chmod(0o400)
        baseline = digest(image)
        # Never truncate a caller's existing path. CI keeps this new file for
        # the final byte comparison across compilers and guest execution modes.
        with disk.open("xb") as fresh:
            fresh.truncate(size)
        subprocess.run([*command, disk, image, *mode], check=True)
        require(digest(image) == baseline, "Read-only ISO changed")
        image.unlink()

        def readback(raw):
            return subprocess.check_output([*command, "--readback", raw, *mode])

        before = digest(disk)
        require(readback(disk) == expected, "Fresh guest readback mismatch")
        require(digest(disk) == before, "Disk-only guest modified the RAW")
        require(disk.stat().st_size == size, "RAW capacity changed")
        with disk.open("rb") as stream:
            require(stream.read(offset) == bytes(offset), "Unexpected prefix write")
            require(stream.read(len(expected)) == expected, "Backing bytes mismatch")
            while chunk := stream.read(1024 * 1024):
                require(chunk == bytes(len(chunk)), "Unexpected trailing write")

        # A changed payload must be visible through a new guest's DMA even
        # when CD001 and the synthetic marker still match.
        probe = Path(tmp) / "probe.raw"
        shutil.copyfile(disk, probe)
        changed = expected[:-1] + bytes([expected[-1] ^ 1])
        with probe.open("r+b") as stream:
            stream.seek(offset + len(changed) - 1)
            stream.write(changed[-1:])
        require(readback(probe) == changed, "Readback missed a changed disk byte")
    print(f"Fresh guest without ISO PASS raw={before} iso={baseline}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("new_raw", type=Path)
    parser.add_argument("bridge", type=Path)
    parser.add_argument("--native", action="store_true")
    args = parser.parse_args()
    run(args.iso, args.new_raw, args.bridge.resolve(strict=True), args.native)
