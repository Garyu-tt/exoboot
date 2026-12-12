#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Extract a supported witness prefix from a pinned Ubuntu or Arch image.

The default fixture is authenticated Ubuntu linux-image-6.8.0-155-generic.
The opt-in Arch fixture is the exact 7.3.6-arch1-2 kernel; see the firmware gate notes.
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

ARCH_KERNEL_SHA256 = "071e7c01602601f2b04af4a60fa180b103aedbba6e2c921089390b758f33e941"
ARCH_PREFIX_SHA256 = {
    24: "7e04d252c988e00d8a6b3de595c70c0daf9b4b762b2a25d1543f1d29ca24248a",
    16: "8292204a259bbf63485c9c5c25c0b68414de75ae2c838a918d6c9bb4f8a59ad2",
    12: "aecf7f5353b08ad86eed4745686334608451d08f1f641bed148e9453b40c1fdd",
    8: "85fcdf9efb7d8791c6dc7038d362659c8908daa2f374216fadca28e3aa2bb498",
    6: "a1625251a00fe575baac82215dacc8f904587a24c197f62b236d1a850a04f7a7",
    2: "7fea48b6ec745c044ed59bc72e75d2e32e80f66d5b8286bdcf96218d8fcfc861",
    3: "db2e8a0eba66cbdd6d3f01c779ad703ba78a7613f63d06ba17f80a8db50fb488",
    4: "85438436eb7062f8a3a402ae79bc04de82bb6a3f2bac0364fa8f05867cf79508",
}
FIXTURES = {
    "ubuntu": (IMAGE_BYTES, KERNEL_SHA256, DECOMPRESSED_BYTES, PREFIX_SHA256),
    "arch": (17445376, ARCH_KERNEL_SHA256, 70678508, ARCH_PREFIX_SHA256),
}


def prefix_for(kernel: Path, mib: int = 2, fixture: str = "ubuntu") -> bytes:
    image_bytes, kernel_hash, decompressed_bytes, prefix_hashes = FIXTURES[fixture]
    if mib not in prefix_hashes:
        raise ValueError(f"{fixture} fixture has no {mib} MiB reference")
    with kernel.open("rb") as stream:
        image = stream.read(image_bytes + 1)
    if len(image) != image_bytes or hashlib.sha256(image).hexdigest() != kernel_hash:
        raise ValueError(f"unexpected {fixture} kernel image hash or length")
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
    if (len(elf) != decompressed_bytes or not elf.startswith(b"\x7fELF")
            or hashlib.sha256(prefix).hexdigest() != prefix_hashes[mib]):
        raise ValueError("unexpected native decoder output")
    return prefix


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture", choices=tuple(FIXTURES), default="ubuntu")
    parser.add_argument("--mib", type=int, choices=sorted({n for profile in FIXTURES.values() for n in profile[3]}), default=2)
    parser.add_argument("kernel", type=Path)
    parser.add_argument("prefix", type=Path)
    args = parser.parse_args()
    try:
        result = prefix_for(args.kernel, args.mib, args.fixture)
        with args.prefix.open("xb") as stream:
            stream.write(result)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(2, f"{error}\n")


if __name__ == "__main__":
    main()
