"""Read-only Profile15 profiler, from an already authenticated snapshot.

The report ABI deliberately excludes cache counters. Never substitute zero
for an unobserved counter. The elapsed time is the firmware job wall time,
including management overhead, not an isolated A57 execution timer.
"""
import hashlib
import struct

PROFILES = {
    "537173a33d6d8e349a04346a0859a56e4350d7c004362de8043fcd6db87649c2": ("native-v4", None),
    "2d12fcc95237fa0367f076b502cf586d37bd3f64de3abd12465e0f2f9802a077": ("fixed128", 128),
}

def profile_snapshot(snapshot):
    status = snapshot["status"]
    words = snapshot["words"]
    if len(words) != 137:
        raise ValueError("invalid profiler snapshot length")
    try:
        raw = struct.pack("<137I", *words)
    except (TypeError, struct.error):
        raise ValueError("invalid profiler snapshot words") from None
    if hashlib.sha256(raw).hexdigest() != status["snapshot_sha256"]:
        raise ValueError("profiler snapshot digest mismatch")
    digest = status["runtime_sha256"]
    variant, capacity = PROFILES.get(digest, (None, None))
    accepted = (status["version"] == 4 and variant is not None
                and status["state"] == 3 and status["verdict"] == 1
                and status["stop_observed"] and not status["quarantined"]
                and snapshot["strict_content_pass"] and snapshot["lifecycle_pass"])
    result = {
        "schema": 1, "variant": variant, "runtime_sha256": digest,
        "snapshot_sha256": status["snapshot_sha256"],
        "run_id": status["run_id"],
        "available": bool(accepted), "scope": "ELF4 checkpoint job",
        "linux_boot": False,
        "configured": {
            "fixed_cache_slots": capacity,
            "executable_arena_bytes": 8388608 if variant else None,
        },
        "observed": {
            "retired_guest_instructions": None, "runner_calls": None,
            "job_elapsed_ms": None, "guest_instructions_per_job_second": None,
            "stack_high_water_bytes": None, "stack_usable_bytes": None,
            "stack_guard_ok": None, "allocation_calls": None,
            "cache_hits": None, "cache_misses": None,
            "native_blocks": None, "full_sync_calls": None,
            "sync_elapsed_us": None, "arena_used_bytes": None,
        },
        "qualification": "authenticated-device-report-not-independent-hardware-qualification",
    }
    if not accepted:
        return result
    elapsed = status["elapsed_ms"]
    retired = words[9] | (words[10] << 32)
    calls = words[11]
    if (not 0 < elapsed <= 610000 or not 0 < retired <= words[8]
            or not 0 < calls <= words[8]
            or words[13] != 1 or words[130] != 0xef000
            or not 0 < words[131] <= words[130]
            or words[132] != 1 or words[133] != 0):
        raise ValueError("invalid accepted profiler values")
    result["observed"].update(
        retired_guest_instructions=retired, runner_calls=calls,
        job_elapsed_ms=elapsed,
        guest_instructions_per_job_second=round(retired*1000/elapsed, 2),
        stack_high_water_bytes=words[131], stack_usable_bytes=words[130],
        stack_guard_ok=True, allocation_calls=words[133])
    return result
