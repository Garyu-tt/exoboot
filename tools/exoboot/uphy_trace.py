#!/usr/bin/env python3
"""Offline validation of completed B01 UPHY calibration observations.

Semantic phase names follow Switchroot xusb-tegra210.c.
No MMIO, USB, power control, commands, or operational authorization.
A matching trace is not proof of physical readiness or link training.
"""
import argparse
import json
from pathlib import Path

PHASES = ("calibration_idle", "calibration_done", "calibration_cleared",
          "pll_lock_observed", "resistor_calibration_done",
          "resistor_calibration_cleared")
# 100 ms per bounded polling phase in the reference driver.
MAX_INTERVAL_US = 100_000
# Trace schema caps protect offline input and arithmetic.
MAX_TIMESTAMP_US = (1 << 53) - 1
BOARDS = {2: "Iowa", 3: "Hoag", 4: "Aula"}


def number(value, maximum, name):
    if type(value) is not int or not 0 <= value <= maximum:
        raise ValueError("invalid " + name)
    return value


def validate(trace):
    if not isinstance(trace, dict):
        raise ValueError("trace must be an object")
    if number(trace.get("chip"), 2, "chip") != 2:
        raise ValueError("B01 only")
    board = number(trace.get("board"), 4, "board")
    if board not in BOARDS:
        raise ValueError("unknown B01 board")
    samples = trace.get("samples")
    if not isinstance(samples, list) or len(samples) > len(PHASES):
        raise ValueError("invalid sample count")
    last = None
    observed = []
    issue = None
    for index, sample in enumerate(samples):
        if not isinstance(sample, dict):
            raise ValueError("invalid sample")
        when = number(sample.get("us"), MAX_TIMESTAMP_US, "timestamp")
        if number(sample.get("board"),4,"sample board") != board:
            raise ValueError("sample board changed")
        if number(sample.get("chip"),2,"sample chip") != 2:
            raise ValueError("sample chip changed")
        flags = number(sample.get("flags"),255,"resource flags")
        phase = sample.get("phase")
        if not isinstance(phase,str) or phase not in PHASES:
            raise ValueError("unknown phase")
        # Only normalized observations are accepted, never arbitrary values
        # of register addresses or a request to perform a phase.
        status = sample.get("observed")
        if type(status) is not bool:
            raise ValueError("invalid observation")
        if last is not None and when <= last:
            raise ValueError("timestamps not strictly increasing")
        if issue is not None:
            last = when
            # Later samples cannot turn a failed prefix into a pass.
            continue
        if flags & 192:
            issue = "shared_reset_asserted"
        elif not flags & 1:
            issue = "power_domain_off"
        elif phase != PHASES[index]:
            issue = "phase_order_mismatch"
        elif last is not None and when-last > MAX_INTERVAL_US:
            issue = "observation_interval_exceeded"
        elif not status:
            issue = "phase_not_observed"
        else:
            observed.append(phase)
        last = when
    complete = issue is None and len(observed) == len(PHASES)
    return dict(board=BOARDS[board], observed=observed,
                trace_status="consistent" if complete else "incomplete",
                issue=issue or (None if complete else "missing_observations"),
                authorization="none", link_state="not_observed",
                physical_readiness="unverified")


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("trace",type=Path)
    a=p.parse_args()
    try:
        print(json.dumps(validate(json.loads(a.trace.read_text(encoding="utf-8"))),
                         indent=2,sort_keys=True))
    except (ValueError,OSError) as e:
        p.exit(2,str(e)+"\n")


if __name__=="__main__":
    main()
