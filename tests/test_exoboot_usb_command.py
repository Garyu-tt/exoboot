#!/usr/bin/env python3
import sys, pathlib, struct, zlib, hashlib, unittest
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"tools/exoboot"))
from usb_control import Session, frame, decode, MAGIC, VERSION
class Transport:
    def __init__(self):
        self.blob=bytearray();self.pending=0;self.header=None;self.total=0;self.slot=0
    def write(self,b):
        if self.pending:
            assert len(b)==self.pending
            self.payload=b; self.pending=0
        else:
            self.header=struct.unpack("<8I",b)
            op=self.header[3]
            if op==8:self.pending=self.header[6]
            if op==9:self.pending=32
        return len(b)
    def read(self,n):
        _,_,seq,op,_,a,b,_=self.header
        if op==7:self.slot=a;self.total=b;a,b=4096,b
        elif op==8:
            assert a==len(self.blob);self.blob+=self.payload;a,b=len(self.blob),self.total
        elif op==9:
            assert self.payload==hashlib.sha256(self.blob).digest()
            a,b=len(self.blob),self.slot
        else:a=b=0
        return frame(seq,op,a,b)
class Checks(unittest.TestCase):
    def test_stage(self):
        t=Transport();s=Session(t.write,t.read)
        blob=b"0123456789"*1001
        self.assertEqual(s.stage(2,blob),hashlib.sha256(blob).hexdigest())
        self.assertEqual(t.blob,blob)
    def test_crc(self):
        b=frame(1,1)
        for i in range(32):
            bad=bytearray(b);bad[i]^=1
            with self.assertRaises(ValueError):decode(bad,1,1)
    def test_uncertain(self):
        s=Session(lambda b:len(b)-1,lambda n:b"")
        with self.assertRaises(OSError):s.command(5)
        with self.assertRaises(RuntimeError):s.command(5)
if __name__=="__main__":unittest.main()
