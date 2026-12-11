import itertools
import sys
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from uphy_trace import PHASES,validate,MAX_INTERVAL_US


def trace(phases=PHASES, board=3):
    return dict(chip=2,board=board,samples=[
        dict(chip=2,board=board,phase=p,us=i*100,flags=57,observed=True)
        for i,p in enumerate(phases)])


class Trace(unittest.TestCase):
    def test_all_phase_orders(self):
        for order in itertools.permutations(PHASES):
            r=validate(trace(order))
            self.assertEqual(r["trace_status"]=="consistent",order==PHASES)
            self.assertEqual(r["authorization"],"none")
            self.assertEqual(r["physical_readiness"],"unverified")
    def test_resource_states(self):
        for f in range(256):
            t=trace()
            for s in t["samples"]:s["flags"]=f
            r=validate(t)
            self.assertEqual(r["trace_status"]=="consistent",bool(f&1) and not f&192)
            self.assertEqual(r["link_state"],"not_observed")
    def test_failed_observation_latches(self):
        for i in range(len(PHASES)):
            t=trace();t["samples"][i]["observed"]=False
            r=validate(t)
            self.assertEqual(r["issue"],"phase_not_observed")
            self.assertEqual(r["observed"],list(PHASES[:i]))
    def test_timeout_boundaries(self):
        for i in range(1,len(PHASES)):
            for delta in (MAX_INTERVAL_US-1,MAX_INTERVAL_US,MAX_INTERVAL_US+1):
                t=trace()
                for j,s in enumerate(t["samples"]):
                    s["us"]=j*100+(delta-100 if j>=i else 0)
                r=validate(t)
                self.assertEqual(r["trace_status"]=="consistent",delta<=MAX_INTERVAL_US)
    def test_partial(self):
        for i in range(len(PHASES)):
            r=validate(trace(PHASES[:i]))
            self.assertEqual(r["issue"],"missing_observations")
            self.assertEqual(r["observed"],list(PHASES[:i]))
    def test_all_b01_boards(self):
        for b in (2,3,4):
            self.assertEqual(validate(trace(board=b))["trace_status"],"consistent")
    def test_malformed(self):
        for field,value in (("chip",1),("board",4),("us",True),("us",-1),
                            ("flags",256),("phase","unknown"),("observed",1)):
            t=trace();t["samples"][1][field]=value
            with self.assertRaises(ValueError):validate(t)
        t=trace();t["samples"][1]["us"]=0
        with self.assertRaises(ValueError):validate(t)
        t=trace();t["samples"][0]["observed"]=False;t["samples"][2]["us"]=1
        with self.assertRaises(ValueError):validate(t)
        for t in (None,{},dict(trace(),chip=1),dict(trace(),board=1),
                  dict(trace(),samples="x"),trace(PHASES+PHASES)):
            with self.assertRaises(ValueError):validate(t)
    def test_recorded_reset(self):
        t=trace();t["samples"][0]["flags"]=185
        r=validate(t)
        self.assertEqual(r["issue"],"shared_reset_asserted")
        self.assertEqual(r["observed"],[])

if __name__=="__main__":unittest.main()
