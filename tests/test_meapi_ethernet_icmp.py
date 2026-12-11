import struct,unittest
from ipaddress import IPv4Address
import test_meapi_ethernet_abi as fixture
from test_meapi_ethernet_abi import GW,UP,PEER
from meapi_ethernet_abi import decode_frame
from meapi_dhcp_bootstrap import checksum
from meapi_network_model import GUESTS
from meapi_network_transport import MAX_PAYLOAD

def echo(srcmac,dstmac,src,dst,ident=0,seq=0,kind=8,code=0,body=b"odd",ttl=64):
    ip=bytearray(20);ip[0]=0x45;ip[8]=ttl;ip[9]=1
    ip[2:4]=struct.pack("!H",28+len(body));ip[6:8]=b"\x40\0"
    ip[12:16]=IPv4Address(src).packed;ip[16:20]=IPv4Address(dst).packed
    ip[10:12]=struct.pack("!H",checksum(bytes(ip)))
    msg=bytearray(struct.pack("!BBHHH",kind,code,0,ident,seq)+body)
    msg[2:4]=struct.pack("!H",checksum(bytes(msg)))
    return dstmac+srcmac+b"\x08\x00"+bytes(ip)+bytes(msg)

class EchoTests(unittest.TestCase):
    setup=fixture.AbiTests.setup
    def test_roundtrip_all_roles_modes(self):
        for role in GUESTS:
            for mode in ("bridge","proxy","nat"):
                f,e,s,n,a,mac=self.setup(mode,role)
                for ident,seq in ((0,0),(65535,65535),(1234,7)):
                    tx=echo(mac,GW,"192.0.2.20","203.0.113.8",ident,seq)
                    self.assertTrue(a.send(n,tx,0))
                    out=a.drain("mock",e,0)
                    if mode=="bridge":
                        self.assertEqual(out,tx)
                        rx=echo(GW,mac,"203.0.113.8","192.0.2.20",ident,seq,kind=0)
                        self.assertTrue(a.ingest("mock",e,rx,1))
                        self.assertEqual(a.receive(n,1),rx)
                    else:
                        p=decode_frame(out,UP,PEER)
                        self.assertEqual(p.endpoint.protocol,"icmp_echo")
                        self.assertEqual(p.endpoint.dport,seq)
                        self.assertEqual(p.payload[8],63)
                        self.assertEqual(p.payload[28:],b"odd")
                        self.assertEqual(str(p.endpoint.source),"198.51.100.10" if mode=="nat" else "192.0.2.20")
                        if mode=="proxy":self.assertEqual(p.endpoint.sport,ident)
                        else:self.assertGreaterEqual(p.endpoint.sport,49152)
                        rx=echo(PEER,UP,"203.0.113.8",str(p.endpoint.source),p.endpoint.sport,seq,kind=0)
                        self.assertTrue(a.ingest("mock",e,rx,1))
                        reply=a.receive(n,1);q=decode_frame(reply,GW,mac)
                        self.assertEqual(q.endpoint.dport,ident);self.assertEqual(q.endpoint.sport,seq)
                        self.assertEqual(q.payload[20],0)
                        self.assertEqual(q.payload[28:],b"odd")
                        self.assertEqual(checksum(reply[14:34]),0)
                        self.assertEqual(checksum(reply[34:]),0)
                    # The service uses a monotonic clock: each case uses a fresh fixture.
                    f,e,s,n,a,mac=self.setup(mode,role)

    def test_wrong_direction_and_peer(self):
        f,e,s,n,a,mac=self.setup("nat")
        self.assertFalse(a.send(n,echo(mac,GW,"192.0.2.20","203.0.113.8",kind=0),0))
        self.assertFalse(a.ingest("mock",e,echo(PEER,UP,"203.0.113.8","198.51.100.10",49152,kind=0),0))
        self.assertTrue(a.send(n,echo(mac,GW,"192.0.2.20","203.0.113.8",0,3),0))
        p=decode_frame(a.drain("mock",e,0),UP,PEER)
        ident=p.endpoint.sport
        for src,seq,kind in (("203.0.113.9",3,0),("203.0.113.8",4,0),("203.0.113.8",3,8)):
            self.assertFalse(a.ingest("mock",e,echo(PEER,UP,src,"198.51.100.10",ident,seq,kind),1))
        self.assertIsNone(a.receive(n,1))
        self.assertTrue(a.ingest("mock",e,echo(PEER,UP,"203.0.113.8","198.51.100.10",ident,3,0),1))

    def test_invalid_frames(self):
        f,e,s,n,a,mac=self.setup("nat")
        good=echo(mac,GW,"192.0.2.20","203.0.113.8")
        for cut in range(len(good)):self.assertFalse(a.send(n,good[:cut],0))
        for i in (0,6,12,14,22,26,34,36,38,40,42):
            bad=bytearray(good);bad[i]^=1
            self.assertFalse(a.send(n,bytes(bad),0))
        for kw in (dict(kind=3),dict(kind=11),dict(code=1),dict(ttl=1),dict(body=b"x"*(MAX_PAYLOAD-27))):
            self.assertFalse(a.send(n,echo(mac,GW,"192.0.2.20","203.0.113.8",**kw),0))
        self.assertFalse(s.transport.routes.flows)

    def test_bounds_and_expiration(self):
        f,e,s,n,a,mac=self.setup("nat")
        tx=echo(mac,GW,"192.0.2.20","203.0.113.8",body=b"x"*(MAX_PAYLOAD-28))
        self.assertTrue(a.send(n,tx,0));out=a.drain("mock",e,0)
        self.assertEqual(len(out),MAX_PAYLOAD+14)
        p=decode_frame(out,UP,PEER)
        rx=echo(PEER,UP,"203.0.113.8","198.51.100.10",p.endpoint.sport,kind=0)
        self.assertFalse(a.ingest("mock",e,rx,30))
        self.assertTrue(a.send(n,tx,30));new=decode_frame(a.drain("mock",e,30),UP,PEER)
        self.assertNotEqual(new.endpoint.sport,p.endpoint.sport)
        self.assertFalse(a.ingest("mock",e,rx,30))
        self.assertFalse(a.send(n,tx,100))

    def test_distinct_sequences(self):
        f,e,s,n,a,mac=self.setup("nat")
        ids=[]
        for seq in range(4):
            self.assertTrue(a.send(n,echo(mac,GW,"192.0.2.20","203.0.113.8",123,seq),0))
            p=decode_frame(a.drain("mock",e,0),UP,PEER)
            ids.append(p.endpoint.sport)
        self.assertEqual(len(set(ids)),4)
        for seq,ident in reversed(list(enumerate(ids))):
            self.assertTrue(a.ingest("mock",e,echo(PEER,UP,"203.0.113.8","198.51.100.10",ident,seq,0),1))
            p=decode_frame(a.receive(n,1),GW,mac)
            self.assertEqual((p.endpoint.sport,p.endpoint.dport),(seq,123))

if __name__=="__main__":unittest.main()
