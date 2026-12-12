import sys,unittest,struct
from pathlib import Path
from ipaddress import IPv4Address
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_network_model import Fabric,Evidence,IPv4Profile,GUESTS
from meapi_address_leases import AddressLeases
from meapi_guest_nic import GuestNICService
from meapi_dhcp_bootstrap import DhcpBootstrap,decode,checksum,DISCOVER,OFFER,REQUEST,ACK,NAK,BROADCAST

def ip(v):return IPv4Address(v).packed
SERVER="192.0.2.1"
ADDR="192.0.2.20"
SMAC=bytes.fromhex("021122334455")
def packet(mac,kind,xid=7,address=ADDR,server=SERVER,extra=b"",udp_checksum=True,mask="255.255.255.0",router=SERVER,seconds=600):
    reply=kind in (OFFER,ACK,NAK)
    p=bytearray(240)
    p[:4]=bytes((2 if reply else 1,1,6,0))
    p[4:8]=struct.pack("!I",xid);p[28:34]=mac;p[236:240]=bytes.fromhex("63825363")
    if reply and kind!=NAK:p[16:20]=ip(address)
    opts=bytes((53,1,kind))
    if kind==REQUEST:opts+=bytes((50,4))+ip(address)
    if reply or kind==REQUEST:opts+=bytes((54,4))+ip(server)
    if kind in (OFFER,ACK):
        opts+=bytes((51,4))+struct.pack("!I",seconds)+bytes((1,4))+ip(mask)+bytes((3,4))+ip(router)
    payload=bytes(p)+opts+extra+b"\xff"
    u=bytearray(struct.pack("!HHHH",67 if reply else 68,68 if reply else 67,8+len(payload),0)+payload)
    h=bytearray(20);h[0]=0x45;h[2:4]=struct.pack("!H",20+len(u));h[8]=64;h[9]=17
    h[12:16]=ip(server if reply else "0.0.0.0");h[16:20]=ip("255.255.255.255")
    h[10:12]=struct.pack("!H",checksum(bytes(h)))
    if udp_checksum:u[6:8]=struct.pack("!H",checksum(bytes(h[12:20])+b"\0\x11"+bytes(u[4:6])+bytes(u)) or 0xffff)
    return BROADCAST+(SMAC if reply else mac)+b"\x08\x00"+bytes(h)+bytes(u)

class Bootstrap(unittest.TestCase):
    def setUp(self):
        self.f=Fabric(b"synthetic-dhcp-bootstrap")
        e=self.f.claim("mock")
        self.e=self.f.attach("mock",e,"lan",Evidence(True,True,True),"192.0.2.0/24",SERVER,"bridge")
        self.f.activate("linux")
        self.l=AddressLeases(self.f,"mock",self.e)
        self.s=GuestNICService(self.l)
        self.n=self.s.open("linux",0)
        self.mac=bytes.fromhex(self.n.mac.replace(":",""))
        self.b=DhcpBootstrap(self.s)
    def guest(self,kind,now=0,**kw):
        frame=packet(self.mac,kind,**kw)
        self.assertEqual(self.b.guest_frame(self.n,frame,now),frame)
    def up(self,kind,now=0,checked=False,**kw):
        frame=packet(self.mac,kind,**kw)
        self.assertEqual(self.b.upstream_frame("mock",self.e,self.n,frame,now,
                         conflict_checked=checked),frame)
    def select(self):
        self.guest(DISCOVER);self.up(OFFER);self.guest(REQUEST)
    def test_dora(self):
        self.assertFalse(self.s.status(self.n,0)["data_ready"])
        self.select()
        self.assertIsNone(self.s.status(self.n,0)["address"])
        self.up(ACK,1,checked=True)
        self.assertEqual(self.s.status(self.n,1)["address"],ADDR)
        self.assertEqual(self.l.leases["linux"].source,"upstream")
        self.assertEqual(self.l.leases["linux"].expires,601)
        self.assertTrue(self.s.status(self.n,1)["data_ready"])
        self.assertIsNone(self.b.pending)
        with self.assertRaises(ValueError):self.up(ACK,1,checked=True)
    def test_truncations_and_corruption(self):
        for kind in (DISCOVER,OFFER,REQUEST,ACK,NAK):
            f=packet(self.mac,kind)
            server=kind in (OFFER,ACK,NAK)
            self.assertEqual(decode(f,self.mac,server=server).kind,kind)
            for n in range(len(f)):
                with self.assertRaises(ValueError):decode(f[:n],self.mac,server=server)
            for i in (0,6,12,14,16,20,22,23,24,26,34,38,42,46,70,278):
                b=bytearray(f);b[i]^=1
                with self.assertRaises(ValueError):decode(bytes(b),self.mac,server=server)
    def test_option_validation(self):
        for extra in (bytes((53,1,1)),bytes((52,1,1)),bytes((54,3,1,2,3)),bytes((3,1,0)),bytes((77,0))):
            with self.assertRaises(ValueError):decode(packet(self.mac,DISCOVER,extra=extra),self.mac)
        self.assertEqual(decode(packet(self.mac,DISCOVER,udp_checksum=False),self.mac).kind,DISCOVER)
    def test_mismatch_and_conflict(self):
        self.select()
        for kw in (dict(xid=8),dict(address="192.0.2.21"),dict(server="192.0.2.2")):
            with self.assertRaises(ValueError):self.up(ACK,1,checked=True,**kw)
        with self.assertRaises(ValueError):self.up(ACK,1)
        self.assertIsNone(self.s.status(self.n,1)["address"])
        self.up(ACK,1,checked=True)
    def test_multiple_offers_and_selection(self):
        self.guest(DISCOVER)
        for i in range(20,28):self.up(OFFER,address=f"192.0.2.{i}")
        with self.assertRaises(ValueError):self.up(OFFER,address="192.0.2.28")
        self.guest(REQUEST,address="192.0.2.27")
        self.up(ACK,checked=True,address="192.0.2.27")
        self.assertEqual(self.s.status(self.n,0)["address"],"192.0.2.27")
    def test_timeout_and_nak(self):
        self.select();self.up(NAK,1)
        self.assertIsNone(self.b.pending)
        self.guest(DISCOVER,2,xid=8);self.up(OFFER,2,xid=8)
        with self.assertRaises(ValueError):self.guest(REQUEST,32,xid=8)
        self.assertIsNone(self.b.pending)
        self.assertIsNone(self.s.status(self.n,32)["address"])
    def test_handoff(self):
        self.select()
        self.f.activate("windows")
        w=self.s.open("windows",1)
        with self.assertRaises(ValueError):self.up(ACK,1,checked=True)
        self.assertIsNone(self.s.status(w,1)["address"])
        self.f.activate("linux");self.n=self.s.open("linux",2)
        with self.assertRaises(ValueError):self.up(ACK,2,checked=True)
        self.assertIsNone(self.s.status(self.n,2)["address"])
    def test_all_guests(self):
        for role in GUESTS:
            self.f.activate(role)
            self.n=self.s.open(role,0)
            self.mac=bytes.fromhex(self.n.mac.replace(":",""))
            self.select();self.up(ACK,checked=True)
            self.assertEqual(self.s.status(self.n,0)["address"],ADDR)
            self.l.release(role,0)

    def test_only_bridge_and_dynamic_address(self):
        self.f.set_profile("lan","bridge","linux",IPv4Profile("192.0.2.21",SERVER))
        with self.assertRaises(ValueError):self.guest(DISCOVER)
        for mode in ("proxy","nat","isolated"):
            f=Fabric(b"synthetic-non-bridge")
            e=f.claim("mock")
            e=f.attach("mock",e,"lan",Evidence(True,True,True),"192.0.2.0/24",
                       None if mode=="isolated" else SERVER,mode)
            f.activate("linux")
            l=AddressLeases(f,"mock",e)
            s=GuestNICService(l,uplink_ip="198.51.100.10" if mode=="nat" else None)
            n=s.open("linux",0)
            with self.assertRaises(ValueError):DhcpBootstrap(s).guest_frame(
                n,packet(bytes.fromhex(n.mac.replace(":","")),DISCOVER),0)

    def test_ack_configuration(self):
        self.select()
        for kw in (dict(mask="255.255.0.0"),dict(router="192.0.2.2"),
                   dict(seconds=0),dict(seconds=86401)):
            with self.assertRaises(ValueError):self.up(ACK,checked=True,**kw)
            self.assertIsNone(self.s.status(self.n,0)["address"])
        self.up(ACK,checked=True)

    def test_retransmission_and_foreign_owner(self):
        self.guest(DISCOVER);req=self.b.pending["request"]
        self.guest(DISCOVER,1)
        self.assertIs(self.b.pending["request"],req)
        f=packet(self.mac,OFFER)
        with self.assertRaises(RuntimeError):self.b.upstream_frame("foreign",self.e,self.n,f,1)
        self.up(OFFER,1);self.guest(REQUEST,1);self.guest(REQUEST,2)
        self.up(ACK,2,checked=True)
if __name__=="__main__":unittest.main()
