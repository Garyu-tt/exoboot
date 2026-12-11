#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Extract an independent 2, 3 or 4 MiB witness prefix from the qualified Ubuntu image.

Use the authenticated linux-image-6.8.0-155-generic=6.8.0-155.155 package.
Replay KERNEL.efi 12000000 PREFIX for 2 MiB, 36000000 for 3 MiB, or 60000000 for 4 MiB.
This does not exercise a working EFI or boot Linux.
"""
import argparse
import ctypes
import hashlib
from pathlib import Path
import struct
import subprocess


KERNEL_SHA256 = "83c9ad01c3198d234cdf451e416bb10f969c369b04855be1b5bcf9133b0c13cd"
PREFIX_SHA256 = {
    2: "9d329a298899c63103aab7a7ae9056ebb97706d3a2403d27186c4b95c3570a13",
    3: "a92852df38d6989e69f33aecaaf21c784d9a01ead7ad133a7bedc7329eb1bd5d",
    4: "a0045bde9b1f6300afc079a33a10afa55dea4011da43af5cc6a12a2be2ff9e4c",
}
IMAGE_BYTES = 15124872
DECOMPRESSED_BYTES = 66692624


def prefix_for(kernel: Path, mib: int = 2) -> bytes:
    with kernel.open("rb") as stream:
        image = stream.read(IMAGE_BYTES + 1)
    if len(image) != IMAGE_BYTES or hashlib.sha256(image).hexdigest() != KERNEL_SHA256:
        raise ValueError("unexpected Ubuntu kernel image hash or length")
    offset, length = struct.unpack_from("<II", image, 0x248)
    start = ((image[0x1F1] or 4) + 1) * 512 + offset
    payload = image[start:start + length]
    if len(payload) != length or payload[:4] != bytes.fromhex("28b52ffd"):
        raise ValueError("unexpected bzImage payload")
    # Use libzstd to find the one frame; do not pass the bzImage size trailer
    # to the independent native decompressor.
    lib = ctypes.CDLL("libzstd.so.1")
    lib.ZSTD_findFrameCompressedSize.argtypes = (ctypes.c_char_p, ctypes.c_size_t)
    lib.ZSTD_findFrameCompressedSize.restype = ctypes.c_size_t
    frame = lib.ZSTD_findFrameCompressedSize(payload, len(payload))
    if not 0 < frame <= len(payload):
        raise ValueError("cannot find the Zstandard frame")
    elf = subprocess.run(
        ["zstd", "-dq", "-c"], input=payload[:frame], stdout=subprocess.PIPE,
        check=True, timeout=30,
    ).stdout
    prefix = elf[:mib * 1024 * 1024]
    if (len(elf) != DECOMPRESSED_BYTES or not elf.startswith(b"\x7fELF")
            or hashlib.sha256(prefix).hexdigest() != PREFIX_SHA256[mib]):
        raise ValueError("unexpected native decoder output")
    return prefix


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mib", type=int, choices=tuple(PREFIX_SHA256), default=2)
    parser.add_argument("kernel", type=Path)
    parser.add_argument("prefix", type=Path)
    args = parser.parse_args()
    try:
        result = prefix_for(args.kernel, args.mib)
        with args.prefix.open("xb") as stream:
            stream.write(result)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(2, f"{error}\n")


if __name__ == "__main__":
    main()
