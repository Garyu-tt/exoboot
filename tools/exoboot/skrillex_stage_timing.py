"""Decode the terminal stage timing packet, not a hardware utilization meter."""
import struct
from skrillex_profile_bus import crc32c
TIMED_RUNTIME_SHA = "ec7f392411fddfecade3e280ab75f665ffefd5aad5cb470e05c3f2c9406cd62c"
STAGES = ("lift", "emit", "sync", "execute")
MAX = (1 << 64) - 1

def decode_timing(data, report, counters):
    if len(data) != 100 or len(report) != 137:
        raise ValueError("invalid timing length")
    magic, version, words, generation, report_crc, hz, flags, reserved = struct.unpack_from("<8I", data)
    if ((magic, version, words, generation, report_crc) !=
        (0x31544c53, 1, 25, report[15], report[86]) or
        generation != 1 or not hz or flags or reserved or
        crc32c(data[:96]) != struct.unpack_from("<I", data, 96)[0]):
        raise ValueError("invalid timing header or CRC")
    values = struct.unpack_from("<8Q", data, 32)
    ticks, counts = values[::2], values[1::2]
    total = sum(ticks)
    if (total > MAX or any(t and not n for t,n in zip(ticks, counts)) or
        counts[2] != counters["full_syncs"] + counters["short_syncs"] or
        counts[1] < counters["emitted_blocks"] or counts[3] < counters["native_blocks"]):
        raise ValueError("timing and terminal counters disagree")
    stages = [{"stage": name, "ticks": str(t), "samples": str(n),
               "elapsed_us": round(t*1000000/hz, 3),
               "mean_us": round(t*1000000/(hz*n), 6) if n else None,
               "measured_share_percent": round(100*t/total, 4) if total else None}
              for name,t,n in zip(STAGES,ticks,counts)]
    largest = max(ticks)
    return dict(source="device-reported-terminal-stage-timing", frequency_hz=hz,
        measured_ticks=str(total), stages=stages,
        largest_measured_stages=[name for name,t in zip(STAGES,ticks) if t==largest] if total else [],
        scope="shares of measured stages only; excludes other runtime work",
        calibrated=False)

