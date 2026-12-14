"""Offline decoder for Skrillex native profile bus v1.

A wire record is not authenticated evidence. Do not publish as device
telemetry until the transport binds it to a verified runtime/run identity.
"""
import argparse
import json
import struct
from pathlib import Path

FIELDS = ("calls", "retired", "native_blocks", "cache_hits",
          "hit_attempts", "miss_attempts", "emitted_blocks", "emitted_bytes",
          "replaced_slots", "full_syncs", "short_syncs", "occupied_slots",
          "resident_code_bytes", "peak_slots", "peak_code_bytes")
WIRE = struct.Struct("<4I15Q")
MAX = (1 << 64) - 1

def decode_profile(data):
    if len(data) != WIRE.size:
        raise ValueError("invalid profile size")
    magic, version, size, flags, *values = WIRE.unpack(data)
    if (magic, version, size) != (0x31504653, 1, WIRE.size) or flags & ~1:
        raise ValueError("invalid profile header")
    p = dict(zip(FIELDS, values))
    occupied, resident, peak, peak_bytes = values[-4:]
    if not (occupied <= peak <= 128 and
            occupied <= resident <= occupied * 65536 and
            peak <= peak_bytes <= peak * 65536 and resident <= peak_bytes):
        raise ValueError("invalid occupancy")
    if not p["calls"] and any(values):
        raise ValueError("nonempty profile without calls")
    if flags and MAX not in values[:11]:
        raise ValueError("invalid saturation flag")
    attempts = p["hit_attempts"] + p["miss_attempts"]
    if (p["cache_hits"] > p["hit_attempts"] or
        p["emitted_blocks"] > p["miss_attempts"] or
        p["replaced_slots"] > p["miss_attempts"] or
        p["native_blocks"] > attempts or
        p["full_syncs"] + p["short_syncs"] > attempts or
        p["emitted_bytes"] > p["emitted_blocks"] * 65536):
        # Saturation can obscure cross-counter relations; no rates in this case.
        if not flags:
            raise ValueError("incoherent counters")
    return {"schema": 1, "source": "unverified-offline-record",
            "saturated": bool(flags), "counters": p,
            "hit_attempt_percent": None if flags or not attempts else
                round(100*p["hit_attempts"]/attempts, 4)}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("record", type=Path)
    args = parser.parse_args()
    with args.record.open("rb") as f:
        data = f.read(WIRE.size + 1)
    print(json.dumps(decode_profile(data), indent=2, allow_nan=False))

if __name__ == "__main__":
    main()
