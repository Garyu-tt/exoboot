import sys,struct,zlib,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_screen import reply,download,SIZE,WIDTH,HEIGHT,CHUNK,REPLY,SLOT
class Screen(unittest.TestCase):
    def test_codec(self):
        p=struct.pack("<3I",0,0,SIZE)+b"x"*CHUNK
        h=struct.pack("<5I",REPLY,0,7,1,len(p))
        raw=(h+struct.pack("<I",zlib.crc32(h+p))+p).ljust(SLOT,b"\0")
        self.assertEqual(reply(raw,7,1),(0,0,SIZE,b"x"*CHUNK))
        for i in (0,20,35,535):
            b=bytearray(raw);b[i]^=1
            with self.assertRaises(ValueError):reply(b,7,1)
    def test_frame(self):
        def exchange(p):
            op=struct.unpack_from("<I",p)[0]
            if op==0x100:return 0,SIZE,(WIDTH<<16)|HEIGHT,b""
            off=struct.unpack_from("<I",p,4)[0]
            n=min(CHUNK,SIZE-off)
            return 0,off,SIZE,bytes((i%4 for i in range(off,off+n)))
        frame=download(exchange,clock=lambda:0)
        hdr=f"P6\n{WIDTH} {HEIGHT}\n255\n".encode()
        self.assertEqual(frame,hdr+b"\x02\x01\x00"*(WIDTH*HEIGHT))
    def test_bad(self):
        with self.assertRaises(ValueError):download(lambda p:(0,1,2,b""),clock=lambda:0)
if __name__=="__main__":unittest.main()
