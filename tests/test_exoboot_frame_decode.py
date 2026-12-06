import importlib.util
import io
import pathlib
import struct
import sys
import unittest
root=pathlib.Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location("frame_decode",root/"tools/exoboot/frame_decode.py")
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
def packet(seq,first,rows=1,frame=1,fmt=2,payload=b"\x00\xf8"):
    data=m.META.pack(frame,1,2,fmt,first,rows,2)+payload
    return m.HEADER.pack(b"EXR\x01",2,seq,len(data))+data
class Tests(unittest.TestCase):
    def test_rgb565(self):
        f=m.read_frames(io.BytesIO(packet(0,0)+packet(1,1,payload=b"\x1f\x00")))
        self.assertEqual(m.ppm(f),b"P6\n1 2\n255\n\xff\x00\x00\x00\x00\xff")
    def test_gaps(self):
        for data in (packet(0,0)+packet(2,1),packet(0,0)+packet(1,1,frame=2),packet(0,1),packet(0,0)):
            self.assertIsNone(m.read_frames(io.BytesIO(data)))
    def test_wrap(self):
        self.assertIsNotNone(m.read_frames(io.BytesIO(packet(0xffffffff,0)+packet(0,1))))
    def test_malformed(self):
        for data in (b"x",packet(0,0)[:-1],packet(0,0,rows=3),packet(0,0,fmt=99),
                     m.HEADER.pack(b"EXR\x01",2,0,65537)):
            with self.assertRaises(ValueError):m.read_frames(io.BytesIO(data))
if __name__=="__main__":
    path=pathlib.Path(sys.argv.pop(1))
    with path.open("rb") as f: data=m.ppm(m.read_frames(f))
    assert data==b"P6\n2 2\n255\n"+bytes((255,0,0,0,255,0,0,0,255,255,255,255))
    unittest.main()
