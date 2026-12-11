import sys,queue,unittest,time,json
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_reconnect import SessionState
from meapi_kvm_pad import PadState,NEUTRAL,report
from meapi_kvm_power import PowerPanel
from meapi_http import GatewayView,start_gateway,stop_gateway,WS_AVAILABLE
from test_meapi_ws import raw,unpack
if WS_AVAILABLE:
    from websockets.sync.client import connect

def setup():
    view=GatewayView(demo=True);pad=PadState();power=PowerPanel()
    s=SessionState(queue.Queue(8),queue.Queue(1),pad,power,view)
    s.connected(browser_input=True);pad.enable(True);power.connected(True)
    s.publish((raw((1,2,3)),76,.1))
    return s,view

class LeaseTests(unittest.TestCase):
    def test_arbitration_and_expiry(self):
        s,_=setup();a,b=object(),object();e=s.epoch
        self.assertTrue(s.show(e));self.assertTrue(s.arm_keyboard(e));s.key(e,"j",True)
        self.assertEqual(s.browser_control(a,e,True,[],now=10),"active")
        self.assertEqual(s.pad.snapshot(),NEUTRAL)
        self.assertEqual(s.browser_control(b,e,True,[],now=10.1),"busy")
        self.assertEqual(s.browser_control(a,e,False,["w"],[100,200],now=10.2),"active")
        self.assertEqual(s.pad.snapshot(),report({"w"}))
        s.disarm_keyboard();self.assertEqual(s.pad.snapshot(),report({"w"}))
        self.assertEqual(s.browser_control(a,e,False,["w"],now=12),"busy")
        self.assertEqual(s.pad.snapshot(),NEUTRAL);self.assertTrue(s.commands.empty())
        self.assertEqual(s.browser_control(b,e,True,[],now=12),"active")
        s.browser_release(a);self.assertIs(s.browser_owner,b)
        s.browser_release(b);self.assertIsNone(s.browser_owner)
    def test_validation_and_reset(self):
        s,_=setup();a=object();e=s.epoch
        for keys,point in [(["unknown"],None),(["w","w"],None),([],[-1,0]),([],[True,1]),([], [1280,0]),([{}],None)]:
            with self.assertRaises(ValueError):s.browser_control(a,e,True,keys,point)
        self.assertEqual(s.browser_control(a,e,True,["w"]),"claim-first")
        self.assertEqual(s.browser_control(a,e,True,[]),"active")
        self.assertFalse(s.click(e,(1,2)));self.assertFalse(s.arm_keyboard(e))
        self.assertEqual(s.browser_control(a,e,False,["j"],[20,30]),"active")
        s.reset();self.assertEqual(s.pad.snapshot(),NEUTRAL);self.assertTrue(s.commands.empty())
        self.assertEqual(s.browser_control(a,e,False,[]),"unavailable")
    def test_queue_bound(self):
        s,_=setup();a=object();e=s.epoch
        self.assertEqual(s.browser_control(a,e,True,[]),"active")
        for _ in range(8):self.assertEqual(s.browser_control(a,e,False,[],[1,2]),"active")
        self.assertEqual(s.browser_control(a,e,False,[],[1,2]),"queue-full")
        s.browser_release(a);self.assertTrue(s.commands.empty())

@unittest.skipUnless(WS_AVAILABLE,"optional websockets")
class BrowserWireTests(unittest.TestCase):
    def test_control_and_disconnect(self):
        s,view=setup();server,thread=start_gateway(0,view)
        self.addCleanup(stop_gateway,server,thread)
        url="ws://"+server.authority+"/api/v1/stream";origin="http://"+server.authority
        def request(ws,claim=False,keys=None,point=None,epoch=0):
            ws.send(json.dumps(dict(mode="next",epoch=epoch,claim=claim,keys=keys or [],point=point)))
            return unpack(ws.recv(timeout=2))[0]
        with connect(url,origin=origin,proxy=None,close_timeout=1,max_size=5*1024*1024) as a:
            with connect(url,origin=origin,proxy=None,close_timeout=1,max_size=5*1024*1024) as b:
                self.assertEqual(request(a,True)["control"],"unavailable")
                # The response above sent an initial frame. Both viewers now have a base.
                b.send("next");unpack(b.recv(timeout=2))
                self.assertEqual(request(a,True)["control"],"active")
                self.assertEqual(request(b,True)["control"],"busy")
                self.assertEqual(request(a,keys=["j"],point=[100,200])["control"],"active")
                self.assertEqual(s.pad.snapshot(),report({"j"}));self.assertEqual(s.commands.qsize(),1)
            self.assertIsNotNone(s.browser_owner)
        for _ in range(30):
            if s.browser_owner is None:break
            time.sleep(.02)
        self.assertIsNone(s.browser_owner);self.assertEqual(s.pad.snapshot(),NEUTRAL);self.assertTrue(s.commands.empty())
