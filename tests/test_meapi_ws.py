import sys,struct,json,unittest,http.client
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_http import GatewayView,PPM_HEADER,WIDTH,HEIGHT,start_gateway,stop_gateway,WS_AVAILABLE
if WS_AVAILABLE:
    from websockets.sync.client import connect
    from websockets.exceptions import InvalidStatus,ConnectionClosed

def raw(rgb):return PPM_HEADER+bytes(rgb)*(WIDTH*HEIGHT)
def unpack(data):
    magic,n=struct.unpack_from(">4sI",data)
    assert magic==b"MEF1" and 0<n<=4096
    return json.loads(data[8:8+n]),data[8+n:]

@unittest.skipUnless(WS_AVAILABLE,"optional websockets dependency")
class StreamTests(unittest.TestCase):
    def setUp(self):
        self.view=GatewayView(demo=True)
        self.server,self.thread=start_gateway(0,self.view)
        self.addCleanup(stop_gateway,self.server,self.thread)
        self.origin="http://"+self.server.authority
        self.url="ws://"+self.server.authority+"/api/v1/stream"
    def open(self,origin=None):
        return connect(self.url,origin=origin or self.origin,proxy=None,open_timeout=2,close_timeout=1,max_size=5*1024*1024)
    def test_latest_frame_and_epoch(self):
        self.view.connected(0);self.view.publish(0,(raw((1,2,3)),76,.1))
        with self.open() as ws:
            ws.send("next");s,png=unpack(ws.recv(timeout=2))
            self.assertEqual(s["frame_id"],1);self.assertTrue(png.startswith(bytes((137,80,78,71))))
            ws.send("next");s,png=unpack(ws.recv(timeout=2))
            self.assertEqual(s["frame_id"],1);self.assertFalse(png)
            self.view.publish(0,(raw((2,3,4)),9,.2))
            self.view.publish(0,(raw((3,4,5)),8,.3))
            ws.send("next");s,png=unpack(ws.recv(timeout=2))
            self.assertEqual(s["frame_id"],3);self.assertTrue(png)
            self.view.reset(1);ws.send("next");s,png=unpack(ws.recv(timeout=2))
            self.assertFalse(s["connected"]);self.assertEqual(s["epoch"],1);self.assertFalse(png)
            self.view.connected(1);self.view.publish(1,(raw((4,5,6)),7,.4))
            ws.send("status");s,png=unpack(ws.recv(timeout=2))
            self.assertTrue(s["connected"]);self.assertFalse(png)
            ws.send("next");s,png=unpack(ws.recv(timeout=2))
            self.assertEqual((s["epoch"],s["frame_id"]),(1,1));self.assertTrue(png)
    def test_same_origin_and_read_only(self):
        with self.assertRaises(InvalidStatus):self.open("https://foreign.invalid")
        with self.open() as ws:
            ws.send("power")
            with self.assertRaises(ConnectionClosed) as cm:ws.recv(timeout=2)
            self.assertEqual(cm.exception.rcvd.code,1008)
    def test_bounded_stream_slots_and_http(self):
        clients=[]
        try:
            for _ in range(3):clients.append(self.open())
            with self.assertRaises(InvalidStatus):self.open()
            c=http.client.HTTPConnection("127.0.0.1",self.server.server_port,timeout=2)
            try:
                c.request("GET","/api/v1/status");response=c.getresponse()
                self.assertEqual(response.status,200);self.assertTrue(json.loads(response.read())["capabilities"]["websocket"])
            finally:c.close()
        finally:
            for ws in clients:ws.close()
    def test_credit_required(self):
        self.view.connected(0);self.view.publish(0,(raw((1,2,3)),5,.1))
        with self.open() as ws:
            with self.assertRaises(TimeoutError):ws.recv(timeout=.1)
            ws.send("next");s,png=unpack(ws.recv(timeout=2));self.assertTrue(png)
            with self.assertRaises(TimeoutError):ws.recv(timeout=.1)
