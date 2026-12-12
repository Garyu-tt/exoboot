import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from pcie_readiness import report,full_report,fps_report,preparation_obstacles

R=dict(board=3,chip=2,flags=185,clamp_raw=19969,plle_base=234913026,
       plle_misc=25088,plle_aux=100671600,decoded=0)
S=dict(board=3,chip=2,flags=185,sd3=96,sd3_cfg=48,statsd=0,ldo1=200,ldo1_cfg2=8)

class Readiness(unittest.TestCase):
    def test_real_resource_without_supply(self):
        r=report(R)
        self.assertEqual(r["board"],"Hoag")
        self.assertIn("uphy_reset_asserted",r["resource_observations"])
        self.assertIn("supply_sample_missing",r["unverified"])
        self.assertIsNone(r["supplies"])
        self.assertEqual(r["authorization"],"none")
    def test_all_resource_flags(self):
        for flags in range(256):
            r=report(dict(R,flags=flags))
            self.assertEqual("uphy_reset_asserted" in r["resource_observations"],bool(flags&128))
            self.assertEqual("padctl_reset_asserted" in r["resource_observations"],bool(flags&64))
            self.assertEqual(r["authorization"],"none")
    def test_supply_modes_and_status(self):
        for sd in range(4):
            for ld in range(4):
                for pok in range(4):
                    r=report(R,dict(S,sd3_cfg=sd<<4,ldo1=(ld<<6)|8,
                        statsd=0 if pok&1 else 16,ldo1_cfg2=8 if pok&2 else 0))
                    self.assertEqual(r["supplies"]["sd3"]["power_ok_bit"],bool(pok&1))
                    self.assertEqual(r["supplies"]["ldo1"]["power_ok_bit"],bool(pok&2))
                    self.assertEqual("sd3_mode_not_normal" in r["resource_observations"],sd!=3)
                    self.assertEqual("ldo1_mode_not_normal" in r["resource_observations"],ld!=3)
                    self.assertEqual(r["authorization"],"none")
    def test_all_voltage_selectors(self):
        for sd in range(256):
            for ld in range(64):
                r=report(R,dict(S,sd3=sd,ldo1=192|ld))
                self.assertEqual(r["supplies"]["sd3"]["selector_matches_reference"],sd==96)
                self.assertEqual(r["supplies"]["ldo1"]["selector_matches_reference"],ld==8)
                self.assertIsNone(r["supplies"]["ldo1"]["measured_voltage_uv"])
                self.assertEqual(r["supplies"]["sd3"]["selector_within_bdk_range"],sd<=96)
                self.assertEqual(r["supplies"]["ldo1"]["selector_within_bdk_range"],ld<=10)
                if sd>96:self.assertIsNone(r["supplies"]["sd3"]["selector_uv"])
                if ld>10:self.assertIsNone(r["supplies"]["ldo1"]["selector_uv"])
    def test_legacy_bdk_default_not_mariko_reference(self):
        r=report(R,dict(S,ldo1=202))
        self.assertEqual(r["supplies"]["ldo1"]["selector_uv"],1050000)
        self.assertEqual(r["supplies"]["ldo1"]["reference_uv"],1000000)
        self.assertIn("ldo1_selector_differs_from_reference",r["resource_observations"])
    def test_invalid_inputs(self):
        for resource in (None,{},dict(R,flags=True),dict(R,flags=256),
                         dict(R,board=1),dict(R,decoded=1),dict(R,plle_base=0xffffffff)):
            with self.assertRaises(ValueError):report(resource)
        for supply in ({},dict(S,board=2),dict(S,flags=57),dict(S,sd3=256),
                       dict(S,ldo1_cfg2=False),dict(S,chip=1)):
            with self.assertRaises(ValueError):report(R,supply)
        with self.assertRaises(ValueError):report(dict(R,chip=1,board=1,decoded=1),S)
    def test_fps_report(self):
        d=dict(chip=2,board=3,flags=185,sd3=0,ldo1=0,cfg0=1,cfg1=2,cfg2=3)
        for raw in range(256):
            r=fps_report(dict(d,sd3=raw,ldo1=raw))
            for rail in r["rails"].values():
                self.assertEqual(rail["source"],raw>>6)
                self.assertEqual(rail["control"],"direct_mode" if raw>=192 else "fps")
                self.assertIsNone(rail["physical_enabled"])
        for invalid in (dict(d,sd3=256),dict(d,cfg0=True),dict(d,chip=1,board=1)):
            with self.assertRaises(ValueError):fps_report(invalid)

    def test_preparation(self):
        s=dict(S,sd3_cfg=64,statsd=7,ldo1=10,ldo1_cfg2=195)
        c=dict(board=3,chip=2,flags=185,raw=0)
        f=dict(board=3,chip=2,flags=185,sd3=20,ldo1=192,cfg0=40,cfg1=42,cfg2=40)
        r=full_report(R,s,c,f)["preparation"]
        self.assertEqual(r["obstacle_mask"],252)
        self.assertFalse(r["register_prerequisites_met"])
        self.assertEqual(r["authorization"],"none")
        for flags in range(256):
            rr=dict(R,flags=flags);ss=dict(s,flags=flags,ldo1=200,ldo1_cfg2=8)
            cc=dict(c,flags=flags,raw=256);ff=dict(f,flags=flags)
            got=preparation_obstacles(rr,ss,cc,ff)
            self.assertEqual(got["obstacle_mask"],(64 if flags&192 else 0)|(128 if flags&63!=63 else 0))
            self.assertEqual(got["register_prerequisites_met"],flags==63)
        with self.assertRaises(ValueError):preparation_obstacles(R,s,c,dict(f,flags=0))

    def test_live_fps_full_report(self):
        s=dict(S,sd3_cfg=64,statsd=7,ldo1=10,ldo1_cfg2=195)
        c=dict(board=3,chip=2,flags=185,raw=0)
        f=dict(board=3,chip=2,flags=185,sd3=20,ldo1=192,cfg0=40,cfg1=42,cfg2=40)
        r=full_report(R,s,c,f)
        self.assertEqual(r["supplies"]["sd3"]["control"],"fps")
        self.assertEqual(r["supplies"]["ldo1"]["control"],"direct_mode")
        self.assertNotIn("sd3_mode_not_normal",r["resource_observations"])
        self.assertIn("sd3_fps_controlled",r["resource_observations"])
        self.assertIn("ldo1_mode_not_normal",r["resource_observations"])
        self.assertNotIn("fps_control_source_unverified",r["unverified"])
        self.assertIn("physical_rail_voltage_unmeasured",r["unverified"])
        self.assertEqual(r["authorization"],"none")
        with self.assertRaises(ValueError):full_report(R,s,c,dict(f,flags=63))
        self.assertIsNone(full_report(R,s,c)["fps"])

    def test_live_full_report(self):
        s=dict(S,sd3_cfg=64,statsd=7,ldo1=10,ldo1_cfg2=195)
        c=dict(board=3,chip=2,flags=185,raw=0)
        r=full_report(R,s,c)
        self.assertIn("management_clock_gate_off",r["resource_observations"])
        self.assertEqual(r["supplies"]["ldo1"]["selector_uv"],1050000)
        self.assertEqual(r["authorization"],"none")
        for raw in range(512):
            r=full_report(R,s,dict(c,raw=raw))
            self.assertEqual(r["management_clock"]["gate_enabled"],bool(raw&256))
            self.assertIsNone(r["management_clock"]["physical_frequency_hz"])
        for invalid in (dict(c,board=2),dict(c,flags=63),dict(c,raw=0xffffffff),dict(c,raw=True)):
            with self.assertRaises(ValueError):full_report(R,s,invalid)
        self.assertIn("management_clock_sample_missing",full_report(R,s,None)["unverified"])

    def test_no_hardware_claim(self):
        r=report(dict(R,flags=7),dict(S,flags=7))
        self.assertFalse(r["resource_observations"])
        self.assertEqual(r["authorization"],"none")
        self.assertEqual(r["link_state"],"not_observed")
        self.assertIn("shared_resource_ownership_unverified",r["unverified"])

if __name__=="__main__":unittest.main()
