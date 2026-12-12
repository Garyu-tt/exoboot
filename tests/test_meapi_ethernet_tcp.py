import struct,unittest
from ipaddress import IPv4Address
import test_meapi_ethernet_abi as fixture
from test_meapi_ethernet_abi import GW,UP,PEER
from meapi_ethernet_abi import decode_frame,decode_udp
from meapi_dhcp_bootstrap import checksum
from meapi_network_model import GUESTS
from meapi_network_transport import MAX_PAYLOAD

def tcp(srcmac,dstmac,src,dst,sport=1234,dport=443,flags=2,
        seq=0x12345678,ack=0,options=b"",body=b"",ttl=64):
    h=bytearray(20);h[0]=0x45;h[8]=ttl;h[9]=6
    h[2:4]=struct.pack("!H",40+len(options)+len(body));h[6:8]=b"\x40\0"
    h[12:16]=IPv4Address(src).packed;h[16:20]=IPv4Address(dst).packed
    h[10:12]=struct.pack("!H",checksum(bytes(h)))
    t=bytearray(struct.pack("!HHIIBBHHH",sport,dport,seq,ack,
        ((20+len(options))//4)<<4,flags,4096,0,0)+options+body)
    t[16:18]=struct.pack("!H",checksum(bytes(h[12:20])+b"\0\x06"+len(t).to_bytes(2,"big")+bytes(t)))
    return dstmac+srcmac+b"\x08\x00"+bytes(h)+bytes(t)

class TcpTests(unittest.TestCase):
    setup=fixture.AbiTests.setup
    def test_roundtrip_all_roles_modes(self):
        for role in GUESTS:
            for mode in ("bridge","proxy","nat"):
                f,e,s,n,a,mac=self.setup(mode,role)
                tx=tcp(mac,GW,"192.0.2.20","203.0.113.8",options=b"\x02\x04\x05\xb4")
                self.assertTrue(a.send(n,tx,0));out=a.drain("mock",e,0)
                if mode=="bridge":
                    self.assertEqual(out,tx)
                    rx=tcp(GW,mac,"203.0.113.8","192.0.2.20",443,1234,flags=18,ack=0x12345679)
                    self.assertTrue(a.ingest("mock",e,rx,1));self.assertEqual(a.receive(n,1),rx)
                    continue
                p=decode_frame(out,UP,PEER)
                self.assertEqual(p.endpoint.protocol,"tcp")
                self.assertEqual(str(p.endpoint.source),"198.51.100.10" if mode=="nat" else "192.0.2.20")
                self.assertEqual(p.payload[24:36],tx[38:50])
                self.assertEqual(p.payload[38:],tx[52:])
                rx=tcp(PEER,UP,"203.0.113.8",str(p.endpoint.source),443,p.endpoint.sport,flags=18,ack=0x12345679)
                self.assertTrue(a.ingest("mock",e,rx,1))
                q=decode_frame(a.receive(n,1),GW,mac)
                self.assertEqual(q.endpoint.dport,1234);self.assertEqual(q.payload[8],63)
                self.assertEqual(q.payload[24:36],rx[38:50])
                data=tcp(mac,GW,"192.0.2.20","203.0.113.8",flags=24,body=b"odd")
                self.assertTrue(a.send(n,data,2))
                r=decode_frame(a.drain("mock",e,2),UP,PEER)
                self.assertEqual(r.endpoint,p.endpoint);self.assertEqual(r.payload[40:],b"odd")
    def test_truncation_checksum_and_header_options(self):
        f,e,s,n,a,mac=self.setup("nat")
        good=tcp(mac,GW,"192.0.2.20","203.0.113.8",options=b"\x01\x01\0\0",body=b"odd")
        for i in range(len(good)):
            self.assertFalse(a.send(n,good[:i],0))
        for i in (0,6,12,14,22,26,34,38,46,47,50,54,58):
            bad=bytearray(good);bad[i]^=1;self.assertFalse(a.send(n,bytes(bad),0))
        for opt in (b"\x02\x01\0\0",b"\x01\x01\x02\x04",b"\0\x01\0\0"):
            self.assertFalse(a.send(n,tcp(mac,GW,"192.0.2.20","203.0.113.8",options=opt),0))
        self.assertEqual(len(s.transport.routes.flows),0)
        with self.assertRaises(ValueError):decode_udp(good,mac,GW)
    def test_bounds_and_ttl(self):
        f,e,s,n,a,mac=self.setup("proxy")
        self.assertTrue(a.send(n,tcp(mac,GW,"192.0.2.20","203.0.113.8",body=b"x"*(MAX_PAYLOAD-40)),0))
        self.assertEqual(len(a.drain("mock",e,0)),MAX_PAYLOAD+14)
        self.assertFalse(a.send(n,tcp(mac,GW,"192.0.2.20","203.0.113.8",body=b"x"*(MAX_PAYLOAD-39)),0))
        self.assertFalse(a.send(n,tcp(mac,GW,"192.0.2.20","203.0.113.8",ttl=1),0))
    def test_maximum_options_and_control_flags(self):
        f,e,s,n,a,mac=self.setup("nat")
        for flags in (1,2,4,8,16,18,24,64,128,194):
            tx=tcp(mac,GW,"192.0.2.20","203.0.113.8",flags=flags,
                   seq=0xffffffff,ack=0x76543210,options=bytes([1])*40)
            self.assertTrue(a.send(n,tx,0))
            out=a.drain("mock",e,0)
            p=decode_frame(out,UP,PEER)
            self.assertEqual(p.payload[24:36],tx[38:50])
            self.assertEqual(p.payload[38:],tx[52:])
            self.assertEqual(p.payload[32]>>4,15)

    def test_reverse_tuple_and_lease_expiry(self):
        f,e,s,n,a,mac=self.setup("nat",seconds=2)
        self.assertFalse(a.ingest("mock",e,tcp(PEER,UP,"203.0.113.8","198.51.100.10",443,49152),0))
        self.assertTrue(a.send(n,tcp(mac,GW,"192.0.2.20","203.0.113.8"),0))
        p=decode_frame(a.drain("mock",e,0),UP,PEER)
        self.assertFalse(a.ingest("mock",e,tcp(PEER,UP,"203.0.113.9","198.51.100.10",443,p.endpoint.sport),1))
        self.assertTrue(a.ingest("mock",e,tcp(PEER,UP,"203.0.113.8","198.51.100.10",443,p.endpoint.sport),1))
        self.assertIsNone(a.receive(n,2))
if __name__=="__main__":unittest.main()
