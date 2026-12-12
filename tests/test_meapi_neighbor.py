import unittest
from ipaddress import IPv4Address
import test_meapi_ethernet_abi as fixture
from test_meapi_ethernet_abi import GW,UP,PEER,frame
from meapi_neighbor import DynamicEthernetABI,RouterNeighbor,HEADER,ARP,PROBE_TTL,NEIGHBOR_TTL
from meapi_ethernet_abi import decode_frame

def ip(v):return IPv4Address(v).packed
def reply(source,router,mac=PEER):
    return UP+mac+ARP+HEADER+b"\0\2"+mac+ip(router)+UP+ip(source)

class NeighborTests(unittest.TestCase):
    def setup(self,mode="nat",seconds=100):
        f,e,s,n,_,mac=fixture.AbiTests.setup(self,mode,seconds=seconds)
        source,router,subnet=("198.51.100.10","198.51.100.1","198.51.100.0/24") if mode=="nat" else ("192.0.2.30","192.0.2.1","192.0.2.0/24")
        a=DynamicEthernetABI(s,gateway_mac=GW,uplink_mac=UP,source_ip=source,router_ip=router,subnet=subnet)
        return f,e,s,n,a,mac,source,router

    def test_resolution_roundtrip(self):
        for mode in ("proxy","nat"):
            f,e,s,n,a,mac,source,router=self.setup(mode)
            r=a.resolver
            self.assertTrue(a.send(n,frame(mac,GW,"192.0.2.20","203.0.113.8"),0))
            self.assertIsNone(a.drain("mock",e,0))
            q=r.request("mock",e,0)
            self.assertEqual(q,bytes([255])*6+UP+ARP+HEADER+b"\0\1"+UP+ip(source)+bytes(6)+ip(router))
            self.assertIsNone(r.request("mock",e,0))
            self.assertFalse(r.observe("mock",e,reply(source,router),0))
            self.assertTrue(r.observe("mock",e,reply(source,router),0,verified=True))
            out=a.drain("mock",e,0)
            p=decode_frame(out,UP,PEER)
            self.assertEqual(str(p.endpoint.source),source if mode=="nat" else "192.0.2.20")
            self.assertTrue(a.ingest("mock",e,frame(PEER,UP,"203.0.113.8",str(p.endpoint.source),443,p.endpoint.sport),1))
            self.assertEqual(decode_frame(a.receive(n,1),GW,mac).endpoint.dport,1234)

    def test_malformed_or_unsolicited(self):
        f,e,s,n,a,mac,source,router=self.setup()
        r=a.resolver;b=reply(source,router)
        self.assertFalse(r.observe("mock",e,b,0,verified=True))
        r.request("mock",e,0)
        for cut in range(len(b)):self.assertFalse(r.observe("mock",e,b[:cut],0,verified=True))
        for i in (0,6,12,14,16,18,19,20,22,28,32,38):
            bad=bytearray(b);bad[i]^=1
            self.assertFalse(r.observe("mock",e,bytes(bad),0,verified=True))
        for m in (UP,GW,mac,bytes(6),bytes([255])*6):
            self.assertFalse(r.observe("mock",e,reply(source,router,m),0,verified=True))
        self.assertIsNone(r.lookup("mock",e,0))
        self.assertTrue(r.observe("mock",e,b,0,verified=True))
        self.assertFalse(r.observe("mock",e,reply(source,router,bytes.fromhex("021122334499")),0,verified=True))
        self.assertEqual(r.lookup("mock",e,0),PEER)

    def test_timeout_and_refresh(self):
        f,e,s,n,a,mac,source,router=self.setup()
        r=a.resolver
        r.request("mock",e,0)
        self.assertFalse(r.observe("mock",e,reply(source,router),PROBE_TTL,verified=True))
        self.assertIsNotNone(r.request("mock",e,PROBE_TTL))
        self.assertTrue(r.observe("mock",e,reply(source,router),PROBE_TTL,verified=True))
        self.assertEqual(r.lookup("mock",e,PROBE_TTL+NEIGHBOR_TTL-1),PEER)
        self.assertIsNone(r.lookup("mock",e,PROBE_TTL+NEIGHBOR_TTL))
        new=bytes.fromhex("021122334499")
        r.request("mock",e,65)
        self.assertTrue(r.observe("mock",e,reply(source,router,new),65,verified=True))
        self.assertTrue(a.send(n,frame(mac,GW,"192.0.2.20","203.0.113.8"),65))
        self.assertEqual(a.drain("mock",e,65)[:6],new)

    def test_lease_and_guest_change(self):
        for action in ("reissue","handoff","expire"):
            f,e,s,n,a,mac,source,router=self.setup(seconds=2)
            r=a.resolver;r.request("mock",e,0)
            self.assertTrue(r.observe("mock",e,reply(source,router),0,verified=True))
            if action=="reissue":
                s.leases.release("linux",1)
                s.observe_address("mock",e,s.request_address(n,1),"192.0.2.20",1,source="local",seconds=100,conflict_checked=True)
                self.assertIsNone(r.lookup("mock",e,1))
            else:
                if action=="handoff":f.activate("windows")
                with self.assertRaises(ValueError):r.lookup("mock",e,2)
                self.assertIsNone(r.neighbor)

    def test_reserved_source_address(self):
        f,e,s,n,a,mac,source,router=self.setup("proxy")
        s.leases.accept(s.leases.request("ipmi",0),source,0,source="upstream",
                        seconds=100,conflict_checked=True)
        with self.assertRaises(ValueError):a.resolver.request("mock",e,0)
        self.assertIsNone(a.resolver.neighbor)

    def test_foreign_owner_and_config(self):
        f,e,s,n,a,mac,source,router=self.setup()
        with self.assertRaises(RuntimeError):a.resolver.request("foreign",e,0)
        for addr,gw,net in (("198.51.100.11",router,"198.51.100.0/24"),
                            (source,"203.0.113.1","198.51.100.0/24"),
                            (source,source,"198.51.100.0/24")):
            with self.assertRaises(ValueError):RouterNeighbor(s,uplink_mac=UP,source_ip=addr,router_ip=gw,subnet=net)

if __name__=="__main__":unittest.main()
