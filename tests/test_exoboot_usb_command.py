#!/usr/bin/env python3
import sys, pathlib, struct, zlib, hashlib, unittest
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"tools/exoboot"))
from usb_control import (DeviceRejected, Session, execute_commands, frame, decode,
                         r227_mismatches, verify_r227,
                         R227_EXPECTED, R227_WORDS, MAGIC, VERSION)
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
    def test_device_rejection_advances_and_allows_exit(self):
        class RejectingTransport:
            def __init__(self):self.header=None;self.ops=[]
            def write(self,b):
                self.header=struct.unpack("<8I",b);self.ops.append(self.header[3])
                return len(b)
            def read(self,n):
                _,_,seq,op,_,_,_,_=self.header
                return frame(seq,op,0xa,0xb,status=6 if op==11 else 0)
        t=RejectingTransport();s=Session(t.write,t.read)
        with self.assertRaises(DeviceRejected) as caught:s.command(11)
        self.assertEqual((caught.exception.op,caught.exception.status,
                          caught.exception.a,caught.exception.b),(11,6,0xa,0xb))
        self.assertEqual(s.seq,2);self.assertFalse(s.failed)
        self.assertEqual(s.command(3),(0xa,0xb))
        self.assertEqual(t.ops,[11,3])
    def test_bad_crc_device_status_is_terminal(self):
        def read(_):
            bad=bytearray(frame(1,11,status=6));bad[-1]^=1
            return bad
        s=Session(lambda b:len(b),read)
        with self.assertRaises(ValueError):s.command(11)
        self.assertTrue(s.failed);self.assertEqual(s.seq,1)
    def test_r227_strict_pass(self):
        words=[0]*R227_WORDS
        for index,name,expected in R227_EXPECTED:
            words[index]=expected
        self.assertEqual(r227_mismatches(words),[])
    def test_r227_each_required_word(self):
        words=[0]*R227_WORDS
        for index,name,expected in R227_EXPECTED:
            words[index]=expected
        for index,name,expected in R227_EXPECTED:
            changed=words.copy();changed[index]=expected^1
            self.assertEqual(r227_mismatches(changed),[(index,name,expected^1,expected)])
        unchecked=words.copy();unchecked[43]=0xdeadbeef
        self.assertEqual(r227_mismatches(unchecked),[])
    def test_r227_probe_snapshot_consistency(self):
        words=[0]*R227_WORDS
        for index,name,expected in R227_EXPECTED:words[index]=expected
        self.assertEqual(verify_r227(words[0],words),[])
        with self.assertRaises(ValueError):verify_r227(words[0]^1,words)
    def test_r227_rejects_bad_geometry_and_words(self):
        with self.assertRaises(ValueError):r227_mismatches([0]*(R227_WORDS-1))
        with self.assertRaises(ValueError):r227_mismatches([0]*(R227_WORDS+1))
        words=[0]*R227_WORDS;words[3]=-1
        with self.assertRaises(ValueError):r227_mismatches(words)
        words[3]=0x100000000
        with self.assertRaises(ValueError):r227_mismatches(words)
    def test_command_cleanup_paths(self):
        class RecordingSession:
            def __init__(self,reject=None):
                self.failed=False;self.seq=1;self.ops=[];self.reject=reject or set()
            def command(self,op,a=0,b=0,payload=None):
                self.ops.append(op)
                if op in self.reject:
                    self.seq+=1
                    raise DeviceRejected(op,6,0,0)
                self.seq+=1
                return 0,0
        s=RecordingSession();execute_commands(s,["ping"])
        self.assertEqual(s.ops,[1,3])
        for name,op in (("exit",3),("reload",4),("reboot",5),("poweroff",6)):
            s=RecordingSession();execute_commands(s,[name])
            self.assertEqual(s.ops,[op])
        s=RecordingSession({11})
        with self.assertRaises(DeviceRejected):execute_commands(s,["probe"])
        self.assertEqual(s.ops,[11,3])
        s=RecordingSession({4})
        with self.assertRaises(DeviceRejected):execute_commands(s,["reload"])
        self.assertEqual(s.ops,[4,3])
        s=RecordingSession({3})
        with self.assertRaises(DeviceRejected):execute_commands(s,["exit"])
        self.assertEqual(s.ops,[3])
        s=RecordingSession({1,3})
        with self.assertRaises(DeviceRejected) as caught:execute_commands(s,["ping"])
        self.assertEqual(caught.exception.op,1)
        self.assertEqual(s.ops,[1,3])
    def test_r227_difference_sends_one_exit(self):
        class DifferentSession:
            def __init__(self):self.failed=False;self.seq=1;self.ops=[]
            def command(self,op,a=0,b=0,payload=None):
                self.ops.append(op);self.seq+=1
                if op==11:return 0,R227_WORDS
                if op==12:return 0,0
                return 0,0
        s=DifferentSession()
        with self.assertRaises(RuntimeError):execute_commands(s,["probe"])
        self.assertEqual(s.ops.count(3),1)
        self.assertEqual(s.ops[0],11);self.assertEqual(s.ops[-1],3)
if __name__=="__main__":unittest.main()
