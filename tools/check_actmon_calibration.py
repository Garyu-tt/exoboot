#!/usr/bin/env python3
"""Synthetic calibration regression; no hardware qualification."""
from pathlib import Path
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from actmon_calibrate import report

def fixture(board="T210",clock=408000,source="bpmp",metric="busy_percent"):
    scale=1 if metric=="busy_percent" else 100000
    def row(x,split,run):
        return dict(board=board,firmware="synthetic",source=source,clock_khz=str(clock),
                    period_ms="20",weight="5",metric=metric,configuration="synthetic-fixed",
                    split=split,run_id=run,raw=str(100+10*x),reference=str(x*scale))
    return [row(x,"train",f"train-{j%2}") for j,x in enumerate(range(0,101,5))]+[
        row(x,"validation",f"val-{j%2}") for j,x in enumerate(range(3,99,10))]

class CalibrationTests(unittest.TestCase):
    def test_grid(self):
        for board in ("T210","T210B01"):
            for clock in (204000,408000,816000,1200000):
                for source,metric in (("cpu","busy_percent"),("bpmp","busy_percent"),
                                      ("mc","busy_percent"),("mc","bytes_per_second")):
                    result=report(fixture(board,clock,source,metric))
                    self.assertFalse(result["hardware_qualified"])
                    fit=result["groups"][0]
                    self.assertTrue(fit["accepted"],fit)
                    self.assertAlmostEqual(fit["slope"],0.1 if metric=="busy_percent" else 10000)
                    self.assertLess(fit["validation_max_error"],0.00001)
    def test_groups_not_pooled(self):
        groups=report(fixture(clock=204000)+fixture(clock=408000))["groups"]
        self.assertEqual(len(groups),2)
    def test_run_id_whitespace_does_not_hide_overlap(self):
        rows=fixture()
        for r in rows:
            if r["split"] == "validation" and r["run_id"] == "val-0":
                r["run_id"] = " train-0\t"
        fit=report(rows)["groups"][0]
        self.assertFalse(fit["accepted"])
        self.assertEqual(fit["reason"],"acquisition run leaks across splits")

    def test_run_id_whitespace_does_not_inflate_run_count(self):
        rows=fixture()
        for r in rows:
            if r["split"] == "validation":
                r["run_id"] = "validation" if r["run_id"] == "val-0" else "\tvalidation "
        fit=report(rows)["groups"][0]
        self.assertFalse(fit["accepted"])
        self.assertEqual(fit["reason"],"insufficient independent acquisition runs")

    def test_rejections(self):
        for field,value in (("period_ms","12"),("weight","1024"),("raw","-1"),
                            ("reference","nan"),("reference","101"),("run_id","")):
            rows=fixture();rows[0][field]=value
            with self.assertRaises(ValueError):report(rows)
        rows=fixture()
        for r in rows:
            if r["split"]=="validation":r["run_id"]="train-0"
        self.assertFalse(report(rows)["groups"][0]["accepted"])
        rows=fixture();rows[-1]["reference"]="10"
        self.assertFalse(report(rows)["groups"][0]["accepted"])
        rows=fixture();rows[-1]["raw"]="2000"
        self.assertFalse(report(rows)["groups"][0]["accepted"])
        rows=[r for r in fixture() if r["split"]=="train"]
        self.assertFalse(report(rows)["groups"][0]["accepted"])
        rows=fixture()
        for r in rows:r["reference"]=str(100-float(r["reference"]))
        self.assertFalse(report(rows)["groups"][0]["accepted"])

if __name__=="__main__":
    unittest.main()
