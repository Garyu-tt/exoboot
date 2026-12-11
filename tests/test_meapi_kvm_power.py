import sys,threading,unittest,queue
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_kvm_power import PowerPanel,service_power
from meapi_kvm import capture_loop
class Client:
    def __init__(self,allowed=True,error=False):self.calls=[];self.allowed=allowed;self.error=error
    def info(self):self.calls.append("info");return 48,0,0,self.allowed
    def power(self,a):
        self.calls.append(a)
        if self.error:raise IOError("ambiguous")
class PowerTests(unittest.TestCase):
    def setup_panel(self):
        p=PowerPanel();p.connected(True);return p
    def test_one_shot(self):
        p=self.setup_panel();c=Client();stop=threading.Event()
        self.assertTrue(p.submit(5,0));self.assertFalse(p.submit(6,0))
        self.assertTrue(service_power(p,c,stop,lambda:c.calls.append("release"),lambda:1))
        self.assertEqual(c.calls,["release","info",5]);self.assertEqual(p.status()[0],"ack")
        p.disconnected();self.assertFalse(service_power(p,c,stop,lambda:None,lambda:2))
        self.assertEqual(p.status()[0],"ack")
    def test_expiry(self):
        p=self.setup_panel();c=Client();p.submit(5,0)
        self.assertFalse(service_power(p,c,threading.Event(),lambda:None,lambda:5))
        self.assertEqual(c.calls,[])
    def test_blocked(self):
        p=self.setup_panel();c=Client(False);p.submit(5,0)
        self.assertFalse(service_power(p,c,threading.Event(),lambda:None,lambda:1))
        self.assertEqual(c.calls,["info"]);self.assertFalse(p.submit(5,2))
    def test_unknown(self):
        p=self.setup_panel();c=Client(error=True);p.submit(6,0)
        with self.assertRaises(IOError):service_power(p,c,threading.Event(),lambda:None,lambda:1)
        p.disconnected();self.assertEqual(p.status()[0],"unknown");self.assertFalse(p.submit(6,2))
        self.assertEqual(c.calls,["info",6])
    def test_cancel_preflight(self):
        p=self.setup_panel();c=Client();stop=threading.Event();p.submit(4,0)
        self.assertFalse(service_power(p,c,stop,stop.set,lambda:1));self.assertEqual(c.calls,["info"])
    def test_expiry_during_preflight(self):
        p=self.setup_panel();c=Client();p.submit(4,0);times=iter([1,6])
        self.assertFalse(service_power(p,c,threading.Event(),lambda:None,lambda:next(times)))
        self.assertEqual(c.calls,["info"])
    def test_disconnect_discards(self):
        p=self.setup_panel();p.submit(4,0);p.disconnected()
        self.assertIsNone(p.take(1));self.assertEqual(p.status()[0],"offline")
    def test_worker_stops_on_ack(self):
        p=PowerPanel();c=Client();stop=threading.Event()
        def grab(exchange,between,**kw):
            self.assertTrue(p.submit(5,0));between()
            self.fail("capture must stop")
        with self.assertRaises(InterruptedError):
            capture_loop(c,stop,queue.Queue(),queue.Queue(1),lambda s:None,clock=lambda:1,grab=grab,power=p)
        self.assertTrue(stop.is_set());self.assertEqual(c.calls,["info","info",5])
