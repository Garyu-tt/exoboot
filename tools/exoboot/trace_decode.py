#!/usr/bin/env python3
"""Decode an Exoboot EXTR v1 trace from a local binary file."""
import argparse
import json
import struct
from pathlib import Path

HEADER = struct.Struct("<4sIII")
RECORD = struct.Struct("<QQII")
CAP = 64
STAGES = ("", "start", "memory", "storage", "profile", "handoff", "guest", "recovery")


def decode(data):
    if len(data) < HEADER.size:
        raise ValueError("truncated trace header")
    magic, version, count, width = HEADER.unpack_from(data)
    if magic != b"EXTR" or version != 1 or width != RECORD.size or count > CAP:
        raise ValueError("unsupported trace header")
    if len(data) != HEADER.size + count * RECORD.size:
        raise ValueError("trace length mismatch")
    entries = []
    previous = None
    for seq, tick, stage, status in RECORD.iter_unpack(data[HEADER.size:]):
        if not 1 <= stage < len(STAGES):
            raise ValueError("unknown boot stage")
        if previous is not None and seq != previous + 1:
            raise ValueError("non-contiguous sequence")
        previous = seq
        entries.append(dict(seq=seq, tick=tick, stage=STAGES[stage], status=status))
    return entries


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    args = parser.parse_args()
    try:
        with args.trace.open("rb") as stream:
            data = stream.read(HEADER.size + CAP * RECORD.size + 1)
        print(json.dumps(decode(data), indent=2))
    except (OSError, ValueError) as exc:
        parser.exit(2, f"trace: {exc}\n")


if __name__ == "__main__":
    main()
