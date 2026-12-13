"""Strict decoder for MEAPI telemetry v1; no USB or browser dependencies."""
import struct

METRICS = (
    ("SoC temperature", "°C", 100), ("Battery voltage", "mV", 1),
    ("Battery current", "mA", 1000), ("Battery net power", "W", 1000),
    ("Last UI work", "ms", 1000), ("PCB temperature", "°C", 1),
    ("CPU clock", "MHz", 1000), ("System clock", "MHz", 1000),
    ("EMC clock", "MHz", 1000),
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
    if (st, version, size, len(data)) != (0, 1, 156, 156):
        raise ValueError("invalid telemetry envelope")
    v, count, now = struct.unpack_from("<3I", data)
    if (v, count) != (1, len(METRICS)):
        raise ValueError("invalid telemetry schema")
    rows = []
    for i, (name, unit, scale) in enumerate(METRICS):
        ident, at, value, state = struct.unpack_from("<IIiI", data, 12 + 16*i)
        if ident != i:
            raise ValueError("invalid metric identity")
        row = _sample(at, value, state)
        row.update(id=i, name=name, unit=unit,
                   value=value/scale if state == 1 else None)
        rows.append(row)
    return {"version": v, "device_ms": now, "metrics": rows}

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
