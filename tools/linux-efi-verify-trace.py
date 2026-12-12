#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Compare one host EFI diagnostic trace with a trusted, exact PE image.

Matching file bytes is not evidence of boot, hardware operation or trust in
the trace producer. Relocated code, generated code and writable guest memory
are outside this deliberately file-backed checkpoint.
"""

import argparse
import hashlib
from pathlib import Path
import re
import struct


def executable_ranges(data):
    if len(data) < 64 or data[:2] != b"MZ":
        raise ValueError("expected a DOS/PE image")
    pe, = struct.unpack_from("<I", data, 0x3C)
    if pe < 64 or pe + 24 > len(data) or data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("missing PE signature")
    machine, count = struct.unpack_from("<HH", data, pe + 4)
    optional, = struct.unpack_from("<H", data, pe + 20)
    start = pe + 24 + optional
    if (machine != 0x8664 or not 0 < count <= 96 or optional < 2 or
            start + 40 * count > len(data) or data[pe + 24:pe + 26] != b"\x0b\x02"):
        raise ValueError("expected a bounded AMD64 PE32+ section table")

    ranges = []
    for i in range(count):
        header = start + 40 * i
        vsize, rva, size, offset = struct.unpack_from("<IIII", data, header + 8)
        flags, = struct.unpack_from("<I", data, header + 36)
        if not flags & 0x20000000 or not size:
            continue
        if offset > len(data) or size > len(data) - offset:
            raise ValueError("executable section exceeds file")
        length = min(size, vsize or size)
        if length > (1 << 32) - rva:
            raise ValueError("executable section exceeds the PE RVA domain")
        ranges.append((rva, rva + length, offset))
    if not ranges:
        raise ValueError("missing a file-backed executable section")
    ordered = sorted(ranges)
    if any(left[1] > right[0] for left, right in zip(ordered, ordered[1:])):
        raise ValueError("ambiguous executable sections")
    return ordered


def verify_trace(data, log, expected_sha256):
    actual = hashlib.sha256(data).hexdigest()
    if not re.fullmatch(r"[0-9a-f]{64}", expected_sha256) or actual != expected_sha256:
        raise ValueError("image SHA-256 mismatch")
    ranges = executable_ranges(data)
    base = stop = final = pending = terminal = None
    checked = 0

    def compare(ip, encoded):
        if base is None:
            raise ValueError("missing image mapping")
        bytes_ = bytes.fromhex(encoded)
        if not 1 <= len(bytes_) <= 15:
            raise ValueError("expected a 1–15 byte instruction window")
        rva = ip - base
        for lo, hi, offset in ranges:
            if lo <= rva and rva + len(bytes_) <= hi:
                off = offset + rva - lo
                if data[off:off + len(bytes_)] != bytes_:
                    raise ValueError(f"file bytes differ at RVA 0x{rva:x}")
                return rva
        raise ValueError(f"RIP 0x{ip:x} is outside a file-backed executable window")

    for line in log.splitlines():
        if line.startswith("LINUX_EFI_MAPPED "):
            match = re.fullmatch(
                r"LINUX_EFI_MAPPED base=([0-9a-f]{1,16}) entry=[0-9a-f]{1,16}", line
            )
            if base is not None or not match:
                raise ValueError("invalid or duplicate image mapping")
            base = int(match[1], 16)
        elif line.startswith("LINUX_EFI_STOP "):
            if stop is not None or base is None:
                raise ValueError("invalid or duplicate terminal status")
            stop = line
        elif line.startswith("LINUX_EFI_TRACE "):
            match = re.fullmatch(r"LINUX_EFI_TRACE rip=([0-9a-f]{1,16}) rva=([0-9a-f]{1,16})", line)
            if base is None or stop is None or pending is not None or final is not None or not match:
                raise ValueError("invalid trace checkpoint")
            ip, rva = (int(x, 16) for x in match.groups())
            if ip - base != rva:
                raise ValueError("trace RIP and RVA disagree")
            pending = ip
        elif line.startswith("LINUX_EFI_INSN "):
            match = re.match(
                r"LINUX_EFI_INSN rip=([0-9a-f]{1,16}) next=[0-9a-f]{1,16} "
                r"flags=[0-9a-f]+ bytes=((?:[0-9a-f]{2}){1,15})(?: |$)", line
            )
            if pending is None or not match or int(match[1], 16) != pending:
                raise ValueError("trace instruction has no matching checkpoint")
            compare(pending, match[2])
            pending = None
            checked += 1
            if checked > 64:
                raise ValueError("too many retained instruction windows")
        elif line.startswith("LINUX_EFI_FINAL "):
            match = re.match(r"LINUX_EFI_FINAL rip=([0-9a-f]{1,16})(?: |$)", line)
            if not checked or pending is not None or final is not None or not match:
                raise ValueError("invalid or missing terminal RIP")
            final = int(match[1], 16)
        elif line.startswith("LINUX_EFI_STOP_BYTES "):
            match = re.fullmatch(r"LINUX_EFI_STOP_BYTES ((?:[0-9a-f]{2}){1,15})", line)
            if stop is None or final is None or pending is not None or not match:
                raise ValueError("invalid terminal byte window")
            if terminal is not None:
                raise ValueError("duplicate terminal byte window")
            terminal = compare(final, match[1])
    if pending is not None or terminal is None:
        raise ValueError("missing a complete trace and terminal byte window")
    return checked, terminal


def read_bounded(path, maximum):
    with path.open("rb") as stream:
        data = stream.read(maximum + 1)
    if len(data) > maximum:
        raise ValueError("input exceeds the diagnostic size limit")
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("trace", type=Path)
    parser.add_argument("--sha256", required=True, help="expected SHA-256 of the trusted original image")
    args = parser.parse_args()
    try:
        checked, rva = verify_trace(read_bounded(args.image, 64 * 1024 * 1024),
                                    read_bounded(args.trace, 1024 * 1024).decode("ascii"), args.sha256)
    except (OSError, ValueError, struct.error) as error:
        parser.exit(2, f"{error}\n")
    print(f"Matched {checked} executable windows and terminal RVA 0x{rva:x}; not a boot result.")


if __name__ == "__main__":
    main()
