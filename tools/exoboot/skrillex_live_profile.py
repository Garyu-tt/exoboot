"""Offline live-boundary telemetry decoder. No physical reader is enabled.

Two identical reads are necessary but not sufficient: the hardware reader
must establish visibility, serialization and run identity independently.
"""
import struct
from skrillex_profile_bus import decode_profile, crc32c, FIELDS

LIVE_BYTES = 176
LIVE_MAGIC = 0x3156504c

def decode_live(first, second):
    if len(first) != LIVE_BYTES or len(second) != LIVE_BYTES or first != second:
        raise ValueError("unstable live capture")
    seq, magic, version, words, generation, lo, hi, frequency = struct.unpack_from("<8I", first)
    if (not seq or seq & 1 or (magic, version, words, generation) !=
        (LIVE_MAGIC, 1, 44, 1) or not frequency or
        struct.unpack_from("<I", first, 168)[0]):
        raise ValueError("invalid live header")
    if crc32c(first[:172]) != struct.unpack_from("<I", first, 172)[0]:
        raise ValueError("live CRC mismatch")
    profile = decode_profile(first[32:168])
    if profile["saturated"] or not profile["counters"]["calls"]:
        raise ValueError("live counters unavailable")
    return dict(source="unverified-offline-live-capture", sequence=seq,
        generation=generation, ticks=lo | hi << 32, frequency_hz=frequency,
        counters=profile["counters"])

def interval(previous, current):
    """Caller must establish same boot/session. No cross-run inference."""
    if (previous["generation"] != current["generation"] or
        previous["frequency_hz"] != current["frequency_hz"] or
        current["sequence"] <= previous["sequence"] or
        current["ticks"] <= previous["ticks"]):
        raise ValueError("incomparable live captures")
    before, after = previous["counters"], current["counters"]
    cumulative = FIELDS[:11] + FIELDS[13:]
    if any(after[k] < before[k] for k in cumulative):
        raise ValueError("counter regression")
    delta = {k: after[k]-before[k] for k in FIELDS[:11]}
    ticks = current["ticks"] - previous["ticks"]
    hz = current["frequency_hz"]
    attempts = delta["hit_attempts"] + delta["miss_attempts"]
    if (delta["cache_hits"] > delta["hit_attempts"] or
        delta["emitted_blocks"] > delta["miss_attempts"] or
        delta["replaced_slots"] > delta["miss_attempts"] or
        delta["native_blocks"] > attempts or
        delta["full_syncs"] + delta["short_syncs"] > attempts or
        delta["emitted_bytes"] > delta["emitted_blocks"] * 65536):
        raise ValueError("incoherent interval")
    return dict(source="unverified-offline-interval",
        elapsed_ticks=ticks, frequency_hz=hz,
        guest_ips=round(delta["retired"]*hz/ticks, 2),
        hit_attempt_percent=round(delta["hit_attempts"]*100/attempts, 4) if attempts else None,
        delta=delta, skipped_records=(current["sequence"]-previous["sequence"])//2-1)

LIVE_RUNTIME_SHA = "1d6529f6ab67fa009cf55bf983806748eee04e61ff5a29a63809a91f0e39c530"

def history_page(data, offset, run_id, snapshot_sha, extension_sha):
    if len(data) not in (308,484):
        raise ValueError("invalid history page size")
    version, run, total, start, count, attempts, rejected, duplicates, overwritten = struct.unpack_from("<9I",data)
    if (version!=1 or run!=run_id or not 1<=total<=32 or start!=offset or
        offset%2 or offset>=total or count!=min(2,total-offset) or
        len(data)!=132+176*count or
        data[36:68].hex()!=LIVE_RUNTIME_SHA or
        data[68:100].hex()!=snapshot_sha or data[100:132].hex()!=extension_sha):
        raise ValueError("invalid history page identity")
    if (total+overwritten+rejected+duplicates != attempts+1 or
        (overwritten and total!=32)):
        raise ValueError("invalid history accounting")
    return (total,attempts,rejected,duplicates,overwritten), [
        data[132+i*176:132+(i+1)*176] for i in range(count)]

def history_result(records, terminal_counters, stats):
    if len(records)!=stats[0] or not 1<=len(records)<=32:
        raise ValueError("incomplete history")
    samples=[decode_live(r,r) for r in records]
    if samples[-1]["counters"]!=terminal_counters:
        raise ValueError("history/terminal counters disagree")
    origin=samples[0]["ticks"]
    points=[]
    for i,s in enumerate(samples):
        elapsed=(s["ticks"]-origin)/s["frequency_hz"]
        delta=interval(samples[i-1],s) if i else None
        points.append(dict(sequence=s["sequence"],elapsed_seconds=round(elapsed,6),
            guest_ips=delta["guest_ips"] if delta else None,
            hit_attempt_percent=delta["hit_attempt_percent"] if delta else None,
            skipped_records=delta["skipped_records"] if delta else 0,
            occupied_slots=s["counters"]["occupied_slots"],
            resident_code_bytes=s["counters"]["resident_code_bytes"]))
    return dict(source="device-reported-post-job-history",samples=points,
        attempts=stats[1],rejected=stats[2],duplicates=stats[3],overwritten=stats[4])
