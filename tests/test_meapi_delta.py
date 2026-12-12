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
    def test_compressed_delta(self):
        base=bytes(SIZE);extra=BLOCK-25
        c=bytes([0x1f,65,1,0])+bytes([255])*(extra//255)+bytes([extra%255,0x50])+b"A"*5
        raw=b"B"*BLOCK
        p=b"DLT2"+struct.pack("<III",2,0,len(c))+c+struct.pack("<II",899,BLOCK)+raw
        self.assertEqual(decode(p,base),b"A"*BLOCK+base[BLOCK:-BLOCK]+raw)
        for bad in (p[:-1],p+b"x",b"DLT2"+struct.pack("<III",1,0,0),
                    b"DLT2"+struct.pack("<III",1,0,BLOCK+1)+raw,
                    b"DLT2"+struct.pack("<III",1,900,1)+b"x",
                    b"DLT2"+struct.pack("<III",1,0,1)+b"x"):
            with self.assertRaises(ValueError):decode(bad,base)
        self.assertEqual(decode(b"DLT2"+bytes(4),base),base)
    def test_negotiation(self):
        for compressed,opcode in ((False,0x104),(True,0x105)):
            d=Delta(compressed)
            def exchange(p):
                op,off=struct.unpack("<II",p)
                self.assertEqual((op,off),(opcode,0))
                return 0,8,1,b""
            # First frame must not be a delta, even an unchanged one.
            def invalid(p):
                if struct.unpack_from("<I",p)[0]==opcode:return exchange(p)
                return 0,0,8,b"DLT2"+bytes(4)
            with self.assertRaises(ValueError):d.grab(invalid,clock=lambda:0)
            self.assertEqual(d.id,0)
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
