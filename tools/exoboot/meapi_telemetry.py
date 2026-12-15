"""Strict decoder for MEAPI telemetry v1/v2/v3/v4; no USB or browser dependencies."""
import struct

METRICS = (
    ("SoC temperature", "°C", 100), ("Battery voltage", "mV", 1),
    ("Battery current", "mA", 1000), ("Battery net power", "W", 1000),
    ("Last UI work", "ms", 1000), ("PCB temperature", "°C", 1),
    ("CPU clock", "MHz", 1000), ("System clock", "MHz", 1000),
    ("EMC clock", "MHz", 1000),
    ("Fan command", "%", 1), ("Fan tachometer", "RPM", 1),
    ("Firmware heap used", "KiB", 1), ("Firmware heap span", "KiB", 1),
    ("Configured DRAM", "MiB", 1), ("VPR", "MiB", 1),
    ("SD capacity", "MiB", 1), ("eMMC user capacity", "MiB", 1),
    ("SD logical read", "KiB/s", 1), ("SD logical write", "KiB/s", 1),
    ("eMMC logical read", "KiB/s", 1), ("eMMC logical write", "KiB/s", 1),
    ("Passive USB RX", "B/s", 1), ("Passive USB TX", "B/s", 1),
    ("USB bulk poll failures", "count", 1), ("Sampler last elapsed", "ms", 1000),
    ("Sampler peak elapsed", "ms", 1000), ("Sampler budget overruns", "count", 1),
    ("ACTMON CPU weighted count", "count", 1), ("ACTMON MC weighted count", "count", 1),
    ("Status task elapsed share", "%", 10000),
    ("ACTMON BPMP weighted count", "count", 1),
)
STATES = ("unobserved", "valid", "failed", "stale")
NA = -2147483648

def _sample(at, value, state):
    if state >= len(STATES) or (state == 1) == (value == NA):
        raise ValueError("invalid telemetry sample")
    if state == 0 and at != 0:
        raise ValueError("invalid unobserved timestamp")
    return {"at_ms": at, "raw": value if state == 1 else None,
            "state": STATES[state]}

def decode_snapshot(result):
    st, version, size, data = result
    expected = {1: 9, 2: 27, 3: 30}.get(version)
    if st or expected is None or size != 12 + 16*expected or len(data) != size:
        raise ValueError("invalid telemetry envelope")
    v, count, now = struct.unpack_from("<3I", data)
    if (v, count) != (version, expected):
        raise ValueError("invalid telemetry schema")
    rows = []
    for i, (name, unit, scale) in enumerate(METRICS[:count]):
        ident, at, value, state = struct.unpack_from("<IIiI", data, 12 + 16*i)
        if ident != i:
            raise ValueError("invalid metric identity")
        row = _sample(at, value, state)
        row.update(id=i, name=name, unit=unit,
                   value=value/scale if state == 1 else None)
        rows.append(row)
    return {"version": v, "device_ms": now, "metrics": rows}

def decode_snapshot_page(result, offset, anchor=None):
    st, version, size, data = result
    if st or version != 4 or size != len(data) or not 40 <= size <= 488:
        raise ValueError("invalid telemetry page envelope")
    v, total, start, count, generation, now = struct.unpack_from("<6I", data)
    if (v != 4 or total != len(METRICS) or start != offset or
            not 0 <= start < total or count != min(29, total-start) or
            size != 24+16*count or (anchor is not None and generation != anchor)):
        raise ValueError("invalid telemetry page schema")
    rows = []
    for i in range(count):
        ident, at, value, state = struct.unpack_from("<IIiI", data, 24+16*i)
        if ident != start+i:
            raise ValueError("invalid page metric identity")
        name, unit, scale = METRICS[ident]
        row = _sample(at, value, state)
        row.update(id=ident, name=name, unit=unit,
                   value=value/scale if state == 1 else None)
        rows.append(row)
    return {"version": 4, "total": total, "offset": start, "generation": generation,
            "device_ms": now, "metrics": rows}

def decode_history(result, ident, limit):
    st, version, size, data = result
    if st or version != 1 or size != len(data) or not 16 <= size <= 400:
        raise ValueError("invalid history envelope")
    v, metric, count, now = struct.unpack_from("<4I", data)
    if (v != 1 or metric != ident or not 0 <= ident < len(METRICS)
            or not 1 <= limit <= 32 or count > limit or size != 16 + 12*count):
        raise ValueError("invalid history schema")
    samples = [_sample(*struct.unpack_from("<IiI", data, 16+12*i))
               for i in range(count)]
    if any(s["state"] not in ("valid", "failed") for s in samples):
        raise ValueError("invalid historical state")
    return {"id": ident, "device_ms": now, "samples": samples}
