import sys,unittest,threading,json
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from test_meapi_browser_control import setup
from test_meapi_ws import unpack
from meapi_http import start_gateway,stop_gateway,WS_AVAILABLE
from meapi_kvm_power import service_power
from meapi_kvm_pad import NEUTRAL
if WS_AVAILABLE:
    from websockets.sync.client import connect
    from websockets.exceptions import ConnectionClosed

class Fake:
    def __init__(self,allowed=True,error=False):self.calls=[];self.allowed=allowed;self.error=error
    def info(self):return 48,0,0,self.allowed
    def power(self,a):
        self.calls.append(a)
        if self.error:raise OSError("simulated ambiguous receipt")

class BrowserPowerTests(unittest.TestCase):
    def test_arbitration_and_one_shot(self):
        s,v=setup();a,b=object(),object();e=s.epoch
        self.assertEqual(s.browser_control(a,e,True,[]),"active")
        self.assertEqual(s.browser_control(a,e,False,["w"],[12,34]),"active")
        self.assertEqual(s.browser_power(b,e,5),"busy")
        self.assertEqual(s.browser_power(a,e,5),"queued")
        self.assertEqual(s.pad.snapshot(),NEUTRAL);self.assertTrue(s.commands.empty())
        self.assertEqual(s.browser_power(a,e,6),"unavailable")
        self.assertTrue(s.show(e));self.assertFalse(s.click(e,(1,2)))
        self.assertFalse(s.arm_keyboard(e))
        self.assertEqual(s.browser_control(a,e,True,[]),"unavailable")
        c=Fake()
        self.assertTrue(service_power(s.power,c,threading.Event(),lambda:None))
        self.assertFalse(service_power(s.power,c,threading.Event(),lambda:None))
        self.assertEqual(c.calls,[5]);self.assertEqual(v.status()["power_state"],"ack")
        s.reset();self.assertEqual(s.browser_power(a,e,5),"unavailable")
        self.assertIn("completion not verified",v.status()["power_message"])
    def test_invalid_and_preflight(self):
        s,v=setup();a=object()
        for e,action in [(True,5),(0,True),(0,7),(0,"5"),(0,[])]:
            with self.assertRaises(ValueError):s.browser_power(a,e,action)
        self.assertEqual(s.browser_power(a,1,5),"unavailable")
        self.assertEqual(s.browser_power(a,0,4),"queued")
        c=Fake(False);self.assertFalse(service_power(s.power,c,threading.Event(),lambda:None))
        self.assertEqual(c.calls,[]);self.assertEqual(v.status()["power_state"],"blocked")
    def test_unknown_receipt_not_repeated(self):
        s,v=setup();a=object();self.assertEqual(s.browser_power(a,0,6),"queued")
        c=Fake(error=True)
        with self.assertRaises(OSError):service_power(s.power,c,threading.Event(),lambda:None)
        self.assertEqual(s.browser_power(a,0,6),"unavailable")
        self.assertFalse(service_power(s.power,c,threading.Event(),lambda:None))
        self.assertEqual(c.calls,[6]);self.assertEqual(v.status()["power_state"],"unknown")

@unittest.skipUnless(WS_AVAILABLE,"optional websockets")
class PowerWireTests(unittest.TestCase):
    def test_frame_gate_and_receipt(self):
        s,v=setup();server,thread=start_gateway(0,v)
        self.addCleanup(stop_gateway,server,thread)
        with connect("ws://"+server.authority+"/api/v1/stream",origin="http://"+server.authority,proxy=None,close_timeout=1,max_size=5*1024*1024) as ws:
            def req(action,epoch=0):
                ws.send(json.dumps(dict(mode="power",epoch=epoch,action=action)))
                return unpack(ws.recv(timeout=2))[0]
            self.assertEqual(req(5)["power_request"],"unavailable")
            self.assertEqual(req(5,1)["power_request"],"unavailable")
            self.assertEqual(req(5)["power_request"],"queued")
            self.assertEqual(req(5)["power_request"],"unavailable")
            c=Fake();service_power(s.power,c,threading.Event(),lambda:None)
            ws.send("status");status=unpack(ws.recv(timeout=2))[0]
            self.assertEqual(status["power_state"],"ack");self.assertEqual(c.calls,[5])
