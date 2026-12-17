#!/usr/bin/env python3
"""Offline ACTMON calibration candidate; never changes firmware or hardware.

Input CSV columns:
board,firmware,source,clock_khz,period_ms,weight,metric,configuration,split,run_id,raw,reference
source: cpu,bpmp,mc; metric: busy_percent (cpu/bpmp/mc) or bytes_per_second (mc)
split: train or validation; reference must be an independent measured value,
not a conversion of raw. Each clock/configuration is fitted independently. configuration identifies\nall other clocks, source selection, board and capture method; run_id identifies\nan independent acquisition run.
"""
import argparse
import csv
import json
import math
from collections import defaultdict
from statistics import mean

FIELDS = ("board", "firmware", "source", "clock_khz", "period_ms", "weight", "metric", "configuration")
LIMITS = {"busy_percent": (100.0, 5.0), "bytes_per_second": (100_000_000_000.0, None)}

def read_groups(rows):
    groups = defaultdict(lambda: {"train": [], "validation": [], "train_runs": set(), "validation_runs": set()})
    for row in rows:
        board, firmware, source, clock, period, weight, metric, configuration = (row[k] for k in FIELDS)
        if board not in ("T210", "T210B01") or not firmware or source not in ("cpu","bpmp","mc"):
            raise ValueError("invalid board, firmware or source")
        clock, period, weight = int(clock), int(period), int(weight)
        if not (0 < clock <= 3_000_000 and period == 20 and weight == 5):
            raise ValueError("unsupported clock or ACTMON configuration")
        if metric not in LIMITS or (metric == "bytes_per_second" and source != "mc"):
            raise ValueError("unsupported reference metric")
        split = row["split"]
        run = row["run_id"].strip()
        if not configuration.strip() or not run:
            raise ValueError("missing configuration or run identity")
        raw, reference = int(row["raw"]), float(row["reference"])
        if split not in ("train","validation") or not 0 <= raw <= 0x7fffffff or not math.isfinite(reference) or not 0 <= reference <= LIMITS[metric][0]:
            raise ValueError("invalid calibration sample")
        group = groups[(board,firmware,source,clock,period,weight,metric,configuration)]
        group[split].append((raw,reference))
        group[split+"_runs"].add(run)
    if not groups:
        raise ValueError("no calibration samples")
    return groups

def fit_group(key, samples):
    train, validation = samples["train"], samples["validation"]
    context = dict(zip(FIELDS,key))
    def reject(reason):
        return {"context": context, "accepted": False, "reason": reason}
    if len(train) < 12 or len(validation) < 6:
        return reject("insufficient independent train/validation samples")
    if samples["train_runs"] & samples["validation_runs"]:
        return reject("acquisition run leaks across splits")
    if len(samples["train_runs"]) < 2 or len(samples["validation_runs"]) < 2:
        return reject("insufficient independent acquisition runs")
    xs, ys = zip(*train)
    low, high = min(xs), max(xs)
    span = max(ys)-min(ys)
    metric = context["metric"]
    if len(set(xs)) < 6 or high == low or span < (60 if metric == "busy_percent" else 1_000_000):
        return reject("insufficient reference coverage")
    if metric == "busy_percent" and (min(ys)>10 or max(ys)<90):
        return reject("missing idle or high-load reference")
    mx,my = mean(xs),mean(ys)
    variance = sum((x-mx)**2 for x in xs)
    slope = sum((x-mx)*(y-my) for x,y in train)/variance
    intercept = my-slope*mx
    if not math.isfinite(slope) or not math.isfinite(intercept) or slope <= 0:
        return reject("nonpositive or invalid slope")
    vx,vy = zip(*validation)
    if len(set(vx))<4 or min(vx)<low or max(vx)>high or max(vy)-min(vy)<span*0.6:
        return reject("validation lacks coverage or extrapolates")
    tolerance = LIMITS[metric][1] or span*0.05
    # Check fit and independently held-out error. Do not clamp predictions.
    training_error = max(abs(slope*x+intercept-y) for x,y in train)
    validation_error = max(abs(slope*x+intercept-y) for x,y in validation)
    if max(training_error,validation_error)>tolerance:
        return reject("reference error exceeds tolerance")
    return {"context":context,"accepted":True,"slope":slope,"intercept":intercept,
            "raw_min":low,"raw_max":high,"train_n":len(train),"validation_n":len(validation),
            "train_runs":len(samples["train_runs"]),"validation_runs":len(samples["validation_runs"]),
            "train_max_error":training_error,"validation_max_error":validation_error,
            "tolerance":tolerance}

def report(rows):
    results = [fit_group(k,v) for k,v in sorted(read_groups(rows).items())]
    return {"schema":1,"status":"offline_candidate_only",
            "hardware_qualified":False,"groups":results}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("csv")
    args=p.parse_args()
    with open(args.csv,newline="",encoding="utf-8") as f:
        result=report(csv.DictReader(f))
    print(json.dumps(result,indent=2,allow_nan=False))
    return 0 if all(g["accepted"] for g in result["groups"]) else 1

if __name__=="__main__":
    raise SystemExit(main())
