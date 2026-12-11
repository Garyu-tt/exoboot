import sys,unittest,struct
from pathlib import Path
from ipaddress import IPv4Address
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_network_model import Fabric,Evidence,GUESTS
from meapi_address_leases import AddressLeases
from meapi_guest_nic import GuestNICService
from meapi_ethernet_abi import EthernetABI,decode_udp
from meapi_dhcp_bootstrap import checksum
from meapi_network_transport import MAX_PAYLOAD

GW=bytes.fromhex("021122334455")
UP=bytes.fromhex("021122334466")
PEER=bytes.fromhex("021122334477")
def frame(srcmac,dstmac,src,dst,sport=1234,dport=443,body=b"test",ttl=64,flags=0x4000,udp_cs=True):
    ip=bytearray(20);ip[0]=0x45;ip[1]=0x28
    ip[2:4]=struct.pack("!H",28+len(body));ip[4:6]=b"\x12\x34"
    ip[6:8]=struct.pack("!H",flags);ip[8]=ttl;ip[9]=17
    ip[12:16]=IPv4Address(src).packed;ip[16:20]=IPv4Address(dst).packed
    ip[10:12]=struct.pack("!H",checksum(bytes(ip)))
    udp=bytearray(struct.pack("!HHHH",sport,dport,8+len(body),0)+body)
    if udp_cs:udp[6:8]=struct.pack("!H",checksum(bytes(ip[12:20])+b"\0\x11"+bytes(udp[4:6])+bytes(udp)) or 65535)
    return dstmac+srcmac+b"\x08\x00"+bytes(ip)+bytes(udp)

class AbiTests(unittest.TestCase):
    def setup(self,mode,role="linux",seconds=100):
        f=Fabric(b"synthetic-ethernet-abi")
        e=f.claim("mock")
        e=f.attach("mock",e,"lab",Evidence(True,True,True),"192.0.2.0/24","192.0.2.1",mode)
        f.activate(role)
        l=AddressLeases(f,"mock",e,pool=["192.0.2.20"] if mode=="nat" else [])
        s=GuestNICService(l,uplink_ip="198.51.100.10" if mode=="nat" else None)
        n=s.open(role,0)
        s.observe_address("mock",e,s.request_address(n,0),"192.0.2.20",0,
                         source="local" if mode=="nat" else "upstream",seconds=seconds,conflict_checked=True)
        a=EthernetABI(s,**({} if mode=="bridge" else dict(gateway_mac=GW,uplink_mac=UP,peer_mac=PEER)))
        return f,e,s,n,a,bytes.fromhex(n.mac.replace(":",""))
    def test_roundtrip_all_guests_modes(self):
        for role in GUESTS:
            for mode in ("bridge","proxy","nat"):
                f,e,s,n,a,mac=self.setup(mode,role)
                tx=frame(mac,GW,"192.0.2.20","203.0.113.8",body=b"odd")
                self.assertTrue(a.send(n,tx,0))
                out=a.drain("mock",e,0)
                if mode=="bridge":
                    self.assertEqual(out,tx)
                    rx=frame(GW,mac,"203.0.113.8","192.0.2.20",443,1234)
                    self.assertTrue(a.ingest("mock",e,rx,0))
                    self.assertEqual(a.receive(n,0),rx)
                    continue
                p=decode_udp(out,UP,PEER)
                self.assertEqual(str(p.endpoint.source),"198.51.100.10" if mode=="nat" else "192.0.2.20")
                self.assertEqual(p.payload[8],63);self.assertEqual(p.payload[1:2],b"(")
                self.assertEqual(p.payload[4:6],b"\x12\x34");self.assertEqual(p.payload[28:],b"odd")
                rx=frame(PEER,UP,"203.0.113.8",str(p.endpoint.source),443,p.endpoint.sport,body=b"reply")
                self.assertTrue(a.ingest("mock",e,rx,1))
                q=decode_udp(a.receive(n,1),GW,mac)
                self.assertEqual(str(q.endpoint.destination),"192.0.2.20")
                self.assertEqual(q.endpoint.dport,1234);self.assertEqual(q.payload[8],63)
                self.assertEqual(q.payload[28:],b"reply")
    def test_reject_invalid_frames_before_route(self):
        f,e,s,n,a,mac=self.setup("nat")
        good=frame(mac,GW,"192.0.2.20","203.0.113.8")
        for i in range(len(good)):self.assertFalse(a.send(n,good[:i],0))
        for i in (0,6,12,14,16,20,22,23,24,26,34,38,40,42):
            bad=bytearray(good);bad[i]^=1;self.assertFalse(a.send(n,bytes(bad),0))
        for kw in (dict(ttl=1),dict(flags=0x2000),dict(sport=68),dict(dport=67),dict(body=b"x"*(MAX_PAYLOAD-27))):
            self.assertFalse(a.send(n,frame(mac,GW,"192.0.2.20","203.0.113.8",**kw),0))
        self.assertFalse(a.send(n,frame(mac,GW,"192.0.2.21","203.0.113.8"),0))
        self.assertEqual(len(s.transport.routes.flows),0)
        self.assertTrue(a.send(n,good,0))
    def test_max_size_and_zero_checksum(self):
        f,e,s,n,a,mac=self.setup("proxy")
        self.assertTrue(a.send(n,frame(mac,GW,"192.0.2.20","203.0.113.8",body=b"x"*(MAX_PAYLOAD-28),udp_cs=False),0))
        out=a.drain("mock",e,0);self.assertEqual(len(out),MAX_PAYLOAD+14)
        self.assertNotEqual(out[40:42],bytes(2));decode_udp(out,UP,PEER)
    def test_unmatched_reply_and_owner(self):
        f,e,s,n,a,mac=self.setup("nat")
        rx=frame(PEER,UP,"203.0.113.8","198.51.100.10",443,49152)
        self.assertFalse(a.ingest("mock",e,rx,0))
        with self.assertRaises(RuntimeError):a.ingest("foreign",e,rx,0)
        self.assertIsNone(a.receive(n,0))
    def test_lease_expiry_flushes(self):
        f,e,s,n,a,mac=self.setup("proxy",seconds=1)
        tx=frame(mac,GW,"192.0.2.20","203.0.113.8")
        self.assertTrue(a.send(n,tx,0))
        self.assertFalse(a.send(n,tx,1));self.assertIsNone(a.receive(n,1))
        with self.assertRaises(ValueError):a.drain("mock",e,1)
    def test_handoff(self):
        f,e,s,n,a,mac=self.setup("nat")
        self.assertTrue(a.send(n,frame(mac,GW,"192.0.2.20","203.0.113.8"),0))
        f.activate("windows");w=s.open("windows",1)
        with self.assertRaises(ValueError):a.receive(n,1)
        req=s.request_address(w,1)
        with self.assertRaises(ValueError):
            s.observe_address("mock",e,req,"192.0.2.20",1,source="local",seconds=100,conflict_checked=True)
        s.leases.release("linux",1)
        s.observe_address("mock",e,req,"192.0.2.20",1,source="local",seconds=100,conflict_checked=True)
        self.assertIsNone(a.drain("mock",e,1))
    def test_ttl_boundary(self):
        f,e,s,n,a,mac=self.setup("nat")
        self.assertTrue(a.send(n,frame(mac,GW,"192.0.2.20","203.0.113.8",ttl=2),0))
        out=a.drain("mock",e,0)
        self.assertEqual(out[22],1)
        self.assertEqual(checksum(out[14:34]),0)
        self.assertEqual(checksum(out[26:34]+b"\0\x11"+out[38:40]+out[34:]),0)
    def test_invalid_mac_config(self):
        f,e,s,n,a,mac=self.setup("nat")
        for gw in (None,bytes(6),b"\xff"*6,mac,UP):
            with self.assertRaises(ValueError):EthernetABI(s,gateway_mac=gw,uplink_mac=UP,peer_mac=PEER)
if __name__=="__main__":unittest.main()
