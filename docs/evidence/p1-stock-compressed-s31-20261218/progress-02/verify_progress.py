#!/usr/bin/env python3
"""Check immutable text slices and their parsed intermediate-run summary."""
import hashlib
import json
from pathlib import Path
import re

root = Path(__file__).resolve().parent
raw = (root / "probes.json").read_bytes()
packet = json.loads(raw)
summary = json.loads((root / "summary.json").read_bytes())
assert hashlib.sha256(raw).hexdigest() == summary["source_sha256"]
assert not packet["completed"] and not summary["completed"]
rows = []
last = None
retired = elapsed = 0
for probe in packet["probes"]:
    text = probe["text"]
    assert last is None or probe["offset"] == last
    last = probe["total_bytes"]
    assert len(text.encode("utf-8")) == last - probe["offset"]
    assert "\ufffd" not in text
    dates = re.findall(r"Fri Dec 18 [0-9:]+ UTC 2026", text)
    identities = re.findall(r"^14550 \(ld-linux-aarch6\).+$", text, re.M)
    if identities:
        parts = identities[-1].strip().split()
        assert parts[2] == "R" and int(parts[21]) == packet["native_starttime"]
    row = {"probe": probe["probe_number"], "utc": dates[-1] if dates else None,
           "offset": probe["offset"], "end": last, "identity_verified": bool(identities)}
    stats = [line for line in text.splitlines() if line.startswith("runtime-stats final=")]
    if stats:
        row["stats"] = dict(re.findall(r"([a-z-]+)=([^ ]+)", stats[-1]))
        values = row["stats"]
        assert values["status"] == "6" and values["final"] == "0"
        assert values["counter-overflow"] == "0" and values["accounting-fault"] == "0"
        assert values["clock-valid"] == "1" and values["mode"] == "native"
        assert values["calls"] == values["results"]
        assert int(values["retired"]) > retired and int(values["elapsed-ns"]) > elapsed
        retired, elapsed = int(values["retired"]), int(values["elapsed-ns"])
    rows.append(row)
assert rows == summary["rows"]
print(json.dumps({"passed": True, "slices": len(rows), "first_offset": rows[0]["offset"],
                  "last_offset": last, "last_retired": retired, "completed": False}, indent=2))
