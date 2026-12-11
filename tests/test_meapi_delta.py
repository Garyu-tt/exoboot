import sys,struct,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_delta import Delta,decode,BLOCK,SIZE
from meapi_screen import CHUNK
class DeltaTests(unittest.TestCase):
    def test_decode(self):
        base=bytes(SIZE)
        self.assertEqual(decode(b"DLT1"+struct.pack("<I",0),base),base)
        block=b"x"*BLOCK
        payload=b"DLT1"+struct.pack("<II",1,899)+block
        self.assertEqual(decode(payload,base),base[:-BLOCK]+block)
        self.assertEqual(decode(base,None),base)
        for p,b in [(payload,None),(payload[:-1],base),(payload+b"x",base),
                    (b"DLT1"+struct.pack("<II",1,900)+block,base),
                    (b"DLT1"+struct.pack("<II",2,0)+block+struct.pack("<I",0)+block,base)]:
            with self.assertRaises(ValueError):decode(p,b)
    def test_keyframe(self):
        packed=bytearray(b"KEY1")
        for off in range(0,SIZE,65536):
            n=min(65536,SIZE-off);extra=n-25
            c=bytes([0x1f,65,1,0])+bytes([255])*(extra//255)+bytes([extra%255,0x50])+b"A"*5
            packed.extend(struct.pack("<II",n,len(c))+c)
        self.assertEqual(decode(packed,None),b"A"*SIZE)
        with self.assertRaises(ValueError):decode(packed[:-1],None)
    def test_sequence(self):
        d=Delta();frame=bytes(SIZE);packets=[]
        def grab(payload,id):
            def exchange(p):
                op,off=struct.unpack("<II",p)
                if op==0x104:packets.append(off);return 0,len(payload),id,b""
                return 0,off,len(payload),payload[off:off+CHUNK]
            return d.grab(exchange,clock=lambda:0)
        grab(frame,1);grab(b"DLT1"+bytes(4),2)
        self.assertEqual(packets,[0,1]);self.assertEqual(d.id,2)
        with self.assertRaises(ValueError):grab(b"DLT1"+bytes(4),2)
        with self.assertRaises(ValueError):grab(b"DLT1"+struct.pack("<I",1),3)
        self.assertEqual(d.id,2);self.assertEqual(d.base,frame)
