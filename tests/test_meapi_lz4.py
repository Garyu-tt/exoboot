import sys,struct,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_lz4 import lz4_block,unpack_frame
from meapi_screen import download,SIZE,WIDTH,HEIGHT,CHUNK
class Packed(unittest.TestCase):
    def test_block(self):
        self.assertEqual(lz4_block(bytes([0x1f,65,1,0,5]),25),b"A"*25)
        for data in (b"\x00\x00\x00",b"\xf0",b"\x10A\x02\x00"):
            with self.assertRaises(ValueError):lz4_block(data,25)
    def test_frame(self):
        # repeated four-byte pixel, followed by 5 final literal bytes
        def block(n):
            # one literal A, match of n-6 bytes, last five literals A
            extra=n-6-4-15
            return bytes([0x1f,65,1,0])+bytes([255])*(extra//255)+bytes([extra%255,0x50])+b"A"*5
        packed=b""
        for off in range(0,SIZE,65536):
            n=min(65536,SIZE-off);c=block(n)
            packed+=struct.pack("<II",n,len(c))+c
        self.assertEqual(unpack_frame(packed,SIZE),b"A"*SIZE)
        def exchange(p):
            if struct.unpack_from("<I",p)[0]==0x103:return 0,len(packed),(WIDTH<<16)|HEIGHT,b""
            off=struct.unpack_from("<I",p,4)[0]
            return 0,off,len(packed),packed[off:off+CHUNK]
        self.assertTrue(download(exchange,clock=lambda:0,compressed=True).endswith(b"A"*(WIDTH*HEIGHT*3)))
        for bad in (packed[:-1],packed+b"x",b"\0"*16):
            with self.assertRaises(ValueError):unpack_frame(bad,SIZE)
if __name__=="__main__":unittest.main()
