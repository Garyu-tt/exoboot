import sys,struct,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_admin import Client
from meapi_kvm import transfer_window
from meapi_screen import read_pixels
from meapi_usb import HEADER
class Windows(unittest.TestCase):
    def test_order(self):
        events=[]
        result=transfer_window([(b"a",1),(b"b",2),(b"c",3),(b"d",4)],
             lambda raw:events.append(raw),lambda seq:(events.append(seq),seq)[1])
        self.assertEqual(events,[b"a",b"b",b"c",b"d",1,2,3,4])
        self.assertEqual(result,[1,2,3,4])
    def test_frame_tail(self):
        source=bytes(i%251 for i in range(4301));calls=[];ticks=[]
        def batch(offsets):
            calls.append(offsets)
            return [(0,o,len(source),source[o:o+500]) for o in offsets]
        self.assertEqual(read_pixels(None,len(source),clock=lambda:0,batch=batch,
                                    between=lambda:ticks.append(1)),source)
        self.assertEqual(calls,[[0,500,1000,1500],[2000,2500,3000,3500],[4000]])
        self.assertEqual(len(ticks),3)
    def test_bad_receipt(self):
        for bad in ([],[(0,1,1,b"x")],[(0,0,1,b"xx")],[(1,0,1,b"x")]):
            with self.assertRaises(ValueError):
                read_pixels(None,1,clock=lambda:0,batch=lambda o:bad)
    def test_client(self):
        def window(req):
            for raw,seq in req:
                self.assertEqual(HEADER.unpack_from(raw)[3],seq)
                self.assertEqual(struct.unpack_from("<I",raw,24)[0],0x101)
            return [(0,struct.unpack_from("<I",raw,28)[0],2000,b"x"*500) for raw,_ in req]
        c=Client(None,b"k"*32,7,window)
        self.assertEqual(len(c.read_batch([0,500,1000,1500])),4);self.assertEqual(c.seq,4)
        for offsets in ([],[0]*5,[0,100],[3686400]):
            with self.assertRaises(ValueError):c.read_batch(offsets)
        self.assertEqual(c.seq,4)
    def test_poison_on_error(self):
        for bad in ([],[(1,0,0,b"")]):
            c=Client(None,b"k"*32,7,lambda req:bad)
            with self.assertRaises(RuntimeError):c.read_batch([0])
            with self.assertRaises(RuntimeError):c.request(b"abcd",False)
            with self.assertRaises(RuntimeError):c.read_batch([0])
            self.assertEqual(c.seq,1)
    def test_short_write_no_replay(self):
        calls=[]
        def send(raw):
            calls.append(raw)
            if raw==b"b":raise IOError("short write")
        with self.assertRaises(IOError):transfer_window([(b"a",1),(b"b",2),(b"c",3)],send,lambda s:None)
        self.assertEqual(calls,[b"a",b"b"])
