import sys,struct,zlib,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_usb import encode,decode,HELLO,REQUEST,REPLY,SLOT
class Codec(unittest.TestCase):
    def test_hello(self):
        f=encode(HELLO,0,42,0)
        self.assertEqual(len(f),SLOT)
        self.assertEqual(struct.unpack_from("<I",f,20)[0],zlib.crc32(f[:20]))
        self.assertFalse(any(f[24:]))
    def test_request(self):
        f=encode(REQUEST,2,42,1,b"abc")
        self.assertEqual(struct.unpack_from("<I",f,20)[0],zlib.crc32(f[:20]+b"abc"))
        self.assertFalse(any(f[27:]))
    def test_reply(self):
        h=struct.pack("<5I",REPLY,0,42,1,12)
        p=struct.pack("<3I",0,1,3)
        f=(h+struct.pack("<I",zlib.crc32(h+p))+p).ljust(SLOT,b"\0")
        self.assertEqual(decode(f,42),(0,1,0,1,3))
        for i in range(len(f)):
            b=bytearray(f);b[i]^=1
            with self.assertRaises(ValueError):decode(b,42)
        with self.assertRaises(ValueError):decode(f,43)
    def test_bad(self):
        for args in [(HELLO,0,0,0,b""),(HELLO,1,42,0,b""),(REQUEST,0,42,0,b"x"),(REQUEST,0,42,1,b"")]:
            with self.assertRaises(ValueError):encode(*args)
if __name__=="__main__":unittest.main()
