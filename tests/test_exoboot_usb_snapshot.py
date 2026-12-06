import pathlib
import sys
import unittest
from types import SimpleNamespace
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"tools/exoboot"))
from usb_snapshot import receive, select_interface, HEADER
from frame_decode import ppm, META

def packet(seq,row,pixel):
    data=META.pack(1,1,2,2,row,1,2)+pixel
    return HEADER.pack(b"EXR\x01",2,seq,len(data))+data

class Interface(list):
    bInterfaceNumber=0
    bAlternateSetting=0
    bInterfaceClass=0xff
    bInterfaceSubClass=0
    bInterfaceProtocol=1

class Tests(unittest.TestCase):
    def test_fragmented(self):
        wire=packet(0,0,b"\x00\xf8")+packet(1,1,b"\x1f\x00")
        chunks=iter([wire[:3],wire[3:17],wire[17:]])
        self.assertEqual(ppm(receive(lambda *_:next(chunks))),b"P6\n1 2\n255\n\xff\x00\x00\x00\x00\xff")
    def test_invalid_header(self):
        with self.assertRaises(ValueError):
            receive(lambda *_:HEADER.pack(b"BAD!",2,0,0))
    def test_deadline(self):
        times=iter([0,0,2])
        with self.assertRaises(TimeoutError):
            receive(lambda *_:b"",timeout=1,clock=lambda:next(times))
    def test_interfaces(self):
        i=Interface([SimpleNamespace(bEndpointAddress=1,bmAttributes=2),
                     SimpleNamespace(bEndpointAddress=129,bmAttributes=2)])
        self.assertIs(select_interface([i]),i)
        for items in ([],[i,i]):
            with self.assertRaises(ValueError):select_interface(items)
        i.bInterfaceClass=8
        with self.assertRaises(ValueError):select_interface([i])

if __name__=="__main__":
    unittest.main()
