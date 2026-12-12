import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_wlan_linux import LinuxWlan,WlanError,parse_access_points,split_terse,MAX_APS
# NetworkManager terse mode escapes colons and backslashes.
MAC1=r"02\:11\:22\:33\:44\:55"
MAC2=r"02\:11\:22\:33\:44\:56"
def row(mac=MAC1,ssid="Home",active="*",freq="5180 MHz",signal="84",security="WPA2"):
    return ":".join((active,mac,ssid,freq,signal,security))

class WlanTests(unittest.TestCase):
    def test_realistic_scan_and_escaping(self):
        aps=parse_access_points(row(ssid=r"Home\:5G\\lab")+"\n"+row(MAC2,"Guest","","2412 MHz","40","--"))
        self.assertEqual(len(aps),2)
        self.assertEqual(aps[0].ssid,"Home:5G\\lab")
        self.assertEqual(aps[0].bssid,"02:11:22:33:44:55")
        self.assertEqual(aps[0].frequency_mhz,5180)
        self.assertEqual(aps[0].signal_percent,84)
        self.assertTrue(aps[0].active);self.assertFalse(aps[1].active)
    def test_cached_default_and_explicit_scan(self):
        calls=[]
        def fake(args):calls.append(args);return row()
        backend=LinuxWlan("wlan0",fake)
        self.assertTrue(backend.status()["associated"])
        self.assertEqual(calls[-1][-4:],["ifname","wlan0","--rescan","no"])
        backend.scan(refresh=True)
        self.assertEqual(calls[-1][-4:],["ifname","wlan0","--rescan","yes"])
        self.assertEqual(calls[0][0:4],["--terse","--escape","yes","--fields"])
        with self.assertRaises(ValueError):backend.scan(refresh=1)
    def test_no_association_or_hidden_name(self):
        self.assertFalse(LinuxWlan("wlan0",lambda _: "").status()["associated"])
        self.assertEqual(parse_access_points(row(ssid=""))[0].ssid,"")
    def test_reject_malformed_and_duplicates(self):
        for bad in (row(freq="0"),row(signal="101"),row(signal="-1"),row(mac="notmac"),
                    row(ssid=r"invalid\q"),row()+"\n"+row(),row()+"\n"+row(MAC2),
                    "x"*262145,row(active="yes"),row(ssid="a"*129)):
            with self.subTest(bad=bad[:80]),self.assertRaises(WlanError):parse_access_points(bad)
    def test_interface_validation(self):
        for bad in ("","--help","a b","wlan0;echo","x"*16,None):
            with self.assertRaises(ValueError):LinuxWlan(bad,lambda _: "")
    def test_error_propagates(self):
        def fail(_):raise WlanError("fake failure")
        with self.assertRaises(WlanError):LinuxWlan("wlan0",fail).scan()
    def test_bounded_records(self):
        rows=[row(r"02\:00\:00\:00\:"+f"{i//256:02x}"+r"\:"+f"{i%256:02x}",active="") for i in range(MAX_APS+1)]
        self.assertEqual(len(parse_access_points("\n".join(rows[:-1]))),MAX_APS)
        with self.assertRaises(WlanError):parse_access_points("\n".join(rows))
