import sys,queue,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_reconnect import SessionState,DevicePin,DeviceAbsent,ReconnectRequested,run_reconnect
from meapi_kvm_pad import PadState,NEUTRAL
from meapi_kvm_power import PowerPanel
class Device:
    bus=1
    def __init__(self,ports):self.port_numbers=ports
class Stop:
    def __init__(self):self.done=False;self.waits=[]
    def is_set(self):return self.done
    def set(self):self.done=True
    def wait(self,t):self.waits.append(t)
class ReconnectTests(unittest.TestCase):
    def setup_state(self):
        c=queue.Queue(8);f=queue.Queue(1);p=PadState();power=PowerPanel()
        return SessionState(c,f,p,power)
    def test_identity(self):
        pin=DevicePin()
        with self.assertRaises(DeviceAbsent):pin.select([])
        with self.assertRaises(ValueError):pin.select([Device((1,)),Device((2,))])
        a=Device((1,2));self.assertIs(pin.select([a]),a)
        b=Device((1,2));self.assertIs(pin.select([b]),b)
        with self.assertRaises(ValueError):pin.select([Device((2,))])
        pin=DevicePin();pin.select([Device(())]);self.assertFalse(pin.can_retry())
    def test_stale_input_and_frames(self):
        s=self.setup_state();s.connected();s.pad.enable(True);s.power.connected(True)
        e=s.epoch
        self.assertFalse(s.click(e,(1,2)))
        s.publish((b"a",1,.1));self.assertTrue(s.show(e))
        self.assertTrue(s.click(e,(1,2)));self.assertFalse(s.key(e,"j",True))
        self.assertTrue(s.arm_keyboard(e));self.assertTrue(s.key(e,"j",True))
        self.assertTrue(s.submit_power(e,5));s.reset()
        self.assertTrue(s.commands.empty());self.assertTrue(s.frames.empty())
        self.assertEqual(s.pad.snapshot(),NEUTRAL);self.assertIsNone(s.power.pending)
        s.connected();s.power.new_session();s.power.connected(True)
        self.assertFalse(s.show(e));self.assertFalse(s.submit_power(e,5));self.assertFalse(s.click(e,(1,2)))
        self.assertTrue(s.show(s.epoch));self.assertTrue(s.click(s.epoch,(2,3)))
        self.assertFalse(s.key(s.epoch,"j",True));self.assertTrue(s.arm_keyboard(s.epoch))
        self.assertTrue(s.key(s.epoch,"j",True));s.disarm_keyboard()
        self.assertEqual(s.pad.snapshot(),NEUTRAL)
    def test_backoff_and_no_replay(self):
        s=self.setup_state();pin=DevicePin();stop=Stop();events=[]
        def attempt():
            events.append(s.epoch)
            if len(events)<=2:raise DeviceAbsent("missing")
            if len(events)==3:raise ReconnectRequested()
            stop.set()
        run_reconnect(attempt,stop,s,pin,lambda m:None,lambda e:isinstance(e,OSError))
        self.assertEqual(len(events),4);self.assertEqual(stop.waits,[1,2,1])
        self.assertEqual(len(set(events)),4)
    def test_nonretryable(self):
        s=self.setup_state();stop=Stop();calls=[]
        def attempt():calls.append(1);raise ValueError("bad protocol")
        run_reconnect(attempt,stop,s,DevicePin(),lambda m:None,lambda e:isinstance(e,OSError))
        self.assertEqual(calls,[1]);self.assertEqual(stop.waits,[])
    def test_previous_power_receipt(self):
        s=self.setup_state();s.power.finish("unknown","ACK lost; outcome unknown")
        s.reset();s.power.new_session();s.power.connected(True)
        self.assertEqual(s.power.status()[0],"ready")
        self.assertIn("Previous: ACK lost; outcome unknown",s.power.status()[1])
    def test_no_port_identity_disables_retry(self):
        s=self.setup_state();stop=Stop();pin=DevicePin();pin.select([Device(())]);calls=[]
        def attempt():calls.append(1);raise DeviceAbsent()
        run_reconnect(attempt,stop,s,pin,lambda m:None,lambda e:isinstance(e,OSError))
        self.assertEqual(calls,[1]);self.assertEqual(stop.waits,[])
    def test_capture_ack_is_reconnect_not_stop(self):
        import threading
        from meapi_kvm import capture_loop
        s=self.setup_state();stop=threading.Event();calls=[]
        class Client:
            def info(self):return 48,0,0,1
            def power(self,a):calls.append(a)
        def grab(exchange,between,**kw):
            s.show(s.epoch);self.assertTrue(s.power.submit(5,0));between()
            self.fail("power ACK must exit capture")
        with self.assertRaises(ReconnectRequested):
            capture_loop(Client(),stop,s.commands,s.frames,lambda m:None,clock=lambda:1,
                         grab=grab,pad=s.pad,power=s.power,session=s)
        self.assertFalse(stop.is_set());self.assertEqual(calls,[5])
