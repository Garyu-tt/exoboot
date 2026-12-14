"""Offline decoder for Skrillex native profile bus v1.

A wire record is not authenticated evidence. Do not publish as device
telemetry until the transport binds it to a verified runtime/run identity.
"""
import argparse
import hashlib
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

# Extension lives at mailbox byte offset 0x400, not inside the legacy ABI.
TERMINAL = struct.Struct("<40I")
TERMINAL_MAGIC = 0x3150444c

def crc32c(data):
    crc = 0xffffffff
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0x82f63b78 if crc & 1 else 0)
    return crc ^ 0xffffffff

def decode_terminal_profile(data, report):
    """Correlate a captured extension with the unchanged terminal report.

    Both buffers must come from the same post-stop capture. CRC and matching
    counters detect corruption, not malicious substitution or replay. Until
    BPMP captures the extension under the pinned diagnostic runtime and
    authenticates its provenance, this remains offline evidence only.
    """
    if len(data) != TERMINAL.size or len(report) != 137 * 4:
        raise ValueError("invalid terminal capture size")
    magic, version, count, generation, report_crc = struct.unpack_from("<5I", data)
    if (magic, version, count, generation) != (TERMINAL_MAGIC, 1, 40, 1):
        raise ValueError("invalid terminal profile header")
    if crc32c(data[:-4]) != struct.unpack_from("<I", data, 156)[0]:
        raise ValueError("terminal profile CRC mismatch")
    r = struct.unpack("<137I", report)
    if (r[:4] != (0x34524b53, 1, 87, 16) or r[4] != 14 or
        r[5] != 1 or r[6] != 1 or r[7] != 0x37f or
        r[13] != 1 or r[15] != generation or r[100] != generation or
        r[86] != report_crc or crc32c(report[:344]) != report_crc or
        any(r[87:96]) or r[120] != 5 or r[121] != 12 or any(r[122:129]) or
        r[129] != 0xf0000 or r[130] != 0xef000 or not 0 < r[131] <= r[130] or
        r[132:136] != (1, 0, 1, report_crc) or r[136] != 0x504f5453):
        raise ValueError("terminal report does not match a completed native job")
    result = decode_profile(data[20:156])
    counters = result["counters"]
    retired = r[9] | r[10] << 32
    if (result["saturated"] or not 0 < retired <= r[8] or
        not 0 < r[11] <= r[8] or counters["retired"] != retired or
        counters["calls"] != r[11]):
        raise ValueError("terminal profile/report counters disagree")
    result.update(source="unverified-offline-terminal-capture", generation=generation,
                  report_crc32c=report_crc,
                  report_sha256=hashlib.sha256(report).hexdigest(),
                  extension_sha256=hashlib.sha256(data).hexdigest())
    return result

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("record", type=Path)
    parser.add_argument("--report", type=Path, help="legacy 548-byte terminal report paired with 160-byte extension")
    args = parser.parse_args()
    with args.record.open("rb") as f:
        data = f.read((TERMINAL.size if args.report else WIRE.size) + 1)
    if args.report:
        with args.report.open("rb") as f:
            report = f.read(137*4+1)
        result = decode_terminal_profile(data, report)
    else:
        result = decode_profile(data)
    print(json.dumps(result, indent=2, allow_nan=False))

if __name__ == "__main__":
    main()
