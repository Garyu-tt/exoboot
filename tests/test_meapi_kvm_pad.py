import sys,queue,unittest,threading
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_kvm_pad import PadState,PadService,NEUTRAL,report
from meapi_kvm import capture_loop
class Client:
    def __init__(self):self.calls=[]
    def gamepad(self,*v):self.calls.append(v)
    def info(self):return 48,0,0,1
class PadTests(unittest.TestCase):
    def test_mapping(self):
        self.assertEqual(report({"j","k","Up","a","w","h","g"}),
                         ((1<<3)|(1<<2)|(1<<17),(0,4095,4095,0),(0,0)))
        self.assertEqual(report({"a","d","w","s"}),NEUTRAL)
        self.assertEqual(report({"z","c","Return","BackSpace"})[0],(1<<23)|(1<<7)|(1<<9)|(1<<8))
    def test_focus_and_refresh(self):
        p=PadState();c=Client();s=PadService(p)
        p.key("j",True);self.assertEqual(p.snapshot(),NEUTRAL)
        p.enable(True);p.key("j",True);p.key("j",True)
        self.assertTrue(s.tick(c,0));self.assertFalse(s.tick(c,.05))
        self.assertTrue(s.tick(c,.08));p.clear()
        self.assertTrue(s.tick(c,.081));self.assertEqual(c.calls[-1],NEUTRAL)
        self.assertFalse(s.tick(c,1));p.key("w",True);s.tick(c,2)
        s.release(c);self.assertEqual(c.calls[-1],NEUTRAL)
        s.release(c);self.assertEqual(len(c.calls),5)
        p.enable(False);p.key("j",True);self.assertEqual(p.snapshot(),NEUTRAL)
    def test_ambiguous_no_retry(self):
        p=PadState();p.enable(True);p.key("j",True);s=PadService(p)
        class Bad:
            def gamepad(self,*v):raise IOError("ambiguous")
        with self.assertRaises(IOError):s.tick(Bad(),0)
        self.assertEqual(s.last,NEUTRAL)
    def test_interleave_and_close(self):
        p=PadState();c=Client();stop=threading.Event()
        def grab(exchange,between,**kw):
            p.key("j",True);between();p.clear();between()
            p.key("w",True);between();stop.set();return b"frame"
        with self.assertRaises(InterruptedError):
            capture_loop(c,stop,queue.Queue(),queue.Queue(1),lambda s:None,grab=grab,pad=p)
        self.assertEqual(c.calls,[report({"j"}),NEUTRAL,report({"w"}),NEUTRAL])
    def test_legacy(self):
        p=PadState();c=Client();stop=threading.Event()
        c.info=lambda:(44,0,0,1)
        def grab(exchange,between,**kw):
            p.key("j",True);between();stop.set();return b"frame"
        with self.assertRaises(InterruptedError):
            capture_loop(c,stop,queue.Queue(),queue.Queue(1),lambda s:None,grab=grab,pad=p)
        self.assertEqual(c.calls,[])
