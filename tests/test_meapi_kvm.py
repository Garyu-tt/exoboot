import queue,sys,threading,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_kvm import capture_loop,map_point,latest
class KVM(unittest.TestCase):
    def test_coordinates(self):
        self.assertEqual(map_point(639,359,640,360),(1278,718))
        self.assertEqual(map_point(0,0,640,360),(0,0))
        self.assertIsNone(map_point(640,0,640,360))
    def test_latest_only(self):
        q=queue.Queue(1);latest(q,1);latest(q,2)
        self.assertEqual(q.get_nowait(),2)
    def test_interleaved(self):
        for rev in (37,45):
            stop=threading.Event();commands=queue.Queue(8);frames=queue.Queue(1);events=[]
            class Client:
                def info(self):return rev,0,0,1
                def request(self,p,auth=True):events.append(("capture",p,auth));return 0,0,0,b""
                def click(self,x,y):events.append(("click",x,y))
            commands.put((100,200))
            def grab(exchange,compressed,report,between):
                self.assertEqual(compressed,rev>=38)
                exchange(b"first");between();exchange(b"second")
                report(123);return b"frame"
            def clock():
                if len(events)>=3:stop.set()
                return len(events)
            # Stop after frame delivery without interrupting the final between callback.
            class Stop:
                def __init__(self):self.done=False
                def is_set(self):return self.done
                def wait(self,t):self.done=True
            capture_loop(Client(),Stop(),commands,frames,lambda s:None,clock=lambda:len(events),grab=grab)
            self.assertEqual(events,[("capture",b"first",False),("click",100,200),("capture",b"second",False)])
            self.assertEqual(frames.get_nowait(),(b"frame",123,3))
    def test_stop_no_replay(self):
        stop=threading.Event();commands=queue.Queue(8);frames=queue.Queue(1)
        commands.put((1,2))
        class Client:
            def info(self):return 45,0,0,1
            def click(self,x,y):raise IOError("ambiguous")
        def grab(exchange,**kw):kw["between"]()
        with self.assertRaises(IOError):
            capture_loop(Client(),stop,commands,frames,lambda s:None,grab=grab)
        self.assertTrue(commands.empty());self.assertTrue(frames.empty())
