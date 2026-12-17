# SPDX-License-Identifier: GPL-2.0-only
"""Offline interface framing, real Client HMAC path, and queue outcome tests."""
import hmac
import struct
import sys
import threading
import time
import unittest
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_admin import Client
from meapi_kvm import interface_transfer
from meapi_interface import (ABI, OPCODE, MAGIC, PROBE, SNAPSHOT, EVENTS, MUTATE,
    FEATURE_READ, FEATURE_CHANGE, PROBE_BODY, ALL_FIELDS, InterfaceUnavailable, InterfaceEpochMismatch,
    InterfaceBroker, request_command, reply_header)


def reply(command, result=0, extra=b""):
    return struct.pack("<4I",MAGIC,ABI,command,result)+extra


def probe_reply():
    return reply(PROBE,extra=struct.pack("<4IQ",1,30,ABI,2,((1<<14)-1)|(7<<27)))


def mutation():
    return struct.pack("<4I6QI",OPCODE,MUTATE,ABI,1,4,1,9,10,11,1<<5,0x65cfff)


class InterfaceFraming(unittest.TestCase):
    def test_interface_transfer_has_one_total_deadline_and_no_retry(self):
        calls=[];now=[10.0]
        def send(raw,timeout):calls.append(('send',raw,timeout));now[0]+=.4
        def receive(sequence,timeout):calls.append(('read',sequence,timeout));return b'receipt'
        self.assertEqual(interface_transfer(b'one',7,send,receive,clock=lambda:now[0]),b'receipt')
        self.assertEqual(len(calls),2);self.assertEqual(calls[0],('send',b'one',500))
        self.assertTrue(1090<=calls[1][2]<=1100)
        calls.clear()
        def late_send(raw,timeout):calls.append('send');now[0]+=2
        with self.assertRaises(TimeoutError):interface_transfer(b'one',7,late_send,receive,clock=lambda:now[0])
        self.assertEqual(calls,['send'])
        calls.clear()
        def late_read(sequence,timeout):calls.append('read');now[0]+=2;return b'late'
        with self.assertRaises(TimeoutError):interface_transfer(b'one',7,send,late_read,clock=lambda:now[0])
        self.assertEqual(len(calls),2)

    def test_only_defined_interface_commands(self):
        self.assertEqual(request_command(PROBE_BODY),PROBE)
        self.assertEqual(request_command(struct.pack("<3I2Q",OPCODE,EVENTS,ABI,4,2)),EVENTS)
        self.assertEqual(request_command(struct.pack("<3I4Q",OPCODE,EVENTS,ABI,4,2,9,11)),EVENTS)
        self.assertEqual(request_command(mutation()),MUTATE)
        for body in (b"",PROBE_BODY+b"\0",PROBE_BODY[:11],struct.pack("<3I",0x205,1,ABI),
                     struct.pack("<3I",OPCODE,7,ABI),struct.pack("<3I",OPCODE,1,2),
                     struct.pack("<3I2Q",OPCODE,EVENTS,ABI,0,2),mutation()[:-1],
                     b"x"*481):
            with self.assertRaises(ValueError):request_command(body)
        bad=bytearray(mutation());struct.pack_into("<Q",bad,56,1<<31)
        with self.assertRaises(ValueError):request_command(bytes(bad))
        ident=b"display.backlight"
        read=struct.pack("<4I",OPCODE,FEATURE_READ,ABI,len(ident))+ident
        self.assertEqual(request_command(read),FEATURE_READ)
        change=struct.pack("<4I",OPCODE,FEATURE_CHANGE,ABI,len(ident))+ident+struct.pack("<4QIqI",4,1,9,12,1,50,0)
        self.assertEqual(request_command(change),FEATURE_CHANGE)
        for body in (read+b"x",change[:-1],struct.pack("<4I",OPCODE,FEATURE_READ,ABI,3)+b"a\0b"):
            with self.assertRaises(ValueError):request_command(body)

    def test_strict_reply_shape_and_no_failed_probe_as_support(self):
        self.assertEqual(reply_header(probe_reply(),PROBE),0)
        self.assertEqual(reply_header(reply(PROBE,14),PROBE),14)
        for data in (probe_reply()[:-1],probe_reply()+b"x",reply(PROBE,15),reply(PROBE,14,b"x")):
            with self.assertRaises(ValueError):reply_header(data,PROBE)
        bad=bytearray(probe_reply());struct.pack_into("<Q",bad,32,ALL_FIELDS+1)
        with self.assertRaises(ValueError):reply_header(bytes(bad),PROBE)
        with self.assertRaises(ValueError):reply_header(reply(MUTATE),MUTATE)
        with self.assertRaises(ValueError):reply_header(reply(EVENTS,extra=struct.pack("<I",3)),EVENTS)

    def test_existing_client_signs_once_and_negotiates(self):
        calls=[];key=b"k"*32;nonce=b"n"*32
        def exchange(packet,seq):
            size=struct.unpack_from("<I",packet,16)[0]
            signed=packet[24:24+size];body=signed[:-32]
            self.assertEqual(signed[-32:],hmac.digest(key,nonce+struct.pack("<II",7,seq)+body,"sha256"))
            command=request_command(body);calls.append(command)
            data=probe_reply() if command==PROBE else reply(command,7)
            return 0,ABI,len(data),data
        client=Client(exchange,key,7)
        with self.assertRaises(InterfaceUnavailable):client.interface_exchange(PROBE_BODY)
        client.nonce=nonce
        with self.assertRaises(InterfaceUnavailable):client.interface_exchange(mutation())
        self.assertEqual(calls,[])
        self.assertEqual(client.interface_exchange(PROBE_BODY),probe_reply())
        self.assertEqual(client.interface_exchange(mutation()),reply(MUTATE,7))
        self.assertEqual(calls,[PROBE,MUTATE])

    def test_malformed_mutation_receipt_is_unknown_and_not_retried(self):
        calls=[]
        def exchange(packet,seq):
            command=struct.unpack_from("<I",packet,28)[0];calls.append(command)
            data=probe_reply() if command==PROBE else reply(command)
            return 0,ABI,len(data),data
        client=Client(exchange,b"k"*32,7);client.nonce=b"n"*32
        client.interface_exchange(PROBE_BODY)
        with self.assertRaises(InterfaceUnavailable) as error:client.interface_exchange(mutation())
        self.assertTrue(error.exception.unknown)
        with self.assertRaises(InterfaceUnavailable):client.interface_exchange(mutation())
        self.assertEqual(calls,[PROBE,MUTATE])


class QueueDelivery(unittest.TestCase):
    def setUp(self):
        self.calls=[];self.callback=None;self.threads=[]
        outer=self
        class FakeClient:
            def interface_exchange(self,body):
                command=request_command(body);outer.calls.append(command)
                if command==PROBE:return probe_reply()
                if outer.callback:outer.callback()
                return reply(command,7)
        self.client=FakeClient()
        self.broker=InterfaceBroker(timeout=.06,limit=2)
        self.broker.reset(4);self.broker.attach(self.client,4)

    def tearDown(self):
        self.broker.reset(5)
        for thread in self.threads:
            thread.join(.5)
            self.assertFalse(thread.is_alive())

    def enqueue(self,body):
        result={}
        def submit():
            try:result['receipt']=self.broker.transact(body,expected_epoch=4)
            except Exception as error:result['error']=error
        thread=threading.Thread(target=submit);self.threads.append(thread);thread.start()
        deadline=time.monotonic()+.5
        while True:
            with self.broker.lock:
                pending=next((d for d in self.broker.pending if d.body==body and d.state=='queued'),None)
            if pending is not None or result:break
            if time.monotonic()>=deadline:self.fail("queue admission deadline")
            time.sleep(.001)
        return thread,result,pending

    def test_fifo_and_no_signing_from_http_thread(self):
        snap=struct.pack("<3I",OPCODE,SNAPSHOT,ABI)
        first,a,_=self.enqueue(snap);second,b,_=self.enqueue(mutation())
        with self.assertRaises(InterfaceUnavailable):self.broker.transact(PROBE_BODY)
        self.assertEqual(self.calls,[PROBE])
        self.assertTrue(self.broker.service_one(self.client,4))
        self.assertTrue(self.broker.service_one(self.client,4))
        first.join(.2);second.join(.2)
        self.assertEqual(self.calls,[PROBE,SNAPSHOT,MUTATE])
        self.assertEqual(a['receipt'],(4,reply(SNAPSHOT,7)))
        self.assertEqual(b['receipt'],(4,reply(MUTATE,7)))
        self.assertFalse(self.broker.service_one(self.client,4))

    def test_expired_queue_never_starts_mutation(self):
        thread,result,delivery=self.enqueue(mutation());thread.join(.3)
        self.assertEqual(delivery.state,'expired')
        self.assertFalse(result['error'].unknown)
        self.assertFalse(self.broker.service_one(self.client,4))
        self.assertEqual(self.calls,[PROBE])

    def test_running_timeout_is_unknown_and_late_receipt_is_not_replayed(self):
        self.callback=lambda:time.sleep(.10)
        thread,result,delivery=self.enqueue(mutation())
        self.assertTrue(self.broker.service_one(self.client,4));thread.join(.2)
        self.assertTrue(result['error'].unknown)
        self.assertEqual(delivery.state,'expired')
        self.assertFalse(self.broker.service_one(self.client,4))
        self.assertEqual(self.calls,[PROBE,MUTATE])

    def test_worker_cannot_complete_after_deadline_even_before_waiter_wakes(self):
        now=[100.0];self.broker.clock=lambda:now[0]
        self.callback=lambda:now.__setitem__(0,101.0)
        thread,result,delivery=self.enqueue(mutation())
        self.broker.service_one(self.client,4);thread.join(.2)
        self.assertEqual(delivery.state,'expired');self.assertTrue(result['error'].unknown)
        self.assertNotIn('receipt',result);self.assertEqual(self.calls,[PROBE,MUTATE])

    def test_retired_epoch_cancels_queued_request(self):
        thread,result,delivery=self.enqueue(mutation());self.broker.reset(5);thread.join(.2)
        self.assertEqual(delivery.state,'disconnected')
        self.assertFalse(result['error'].unknown)
        self.assertFalse(self.broker.service_one(self.client,4))
        self.assertEqual(self.calls,[PROBE])

    def test_epoch_admission_rejects_old_intent_before_queue_or_signing(self):
        for epoch in (None,True,-1,1<<64):
            with self.assertRaises(InterfaceUnavailable):self.broker.transact(mutation(),expected_epoch=epoch)
        with self.assertRaises(InterfaceEpochMismatch):self.broker.transact(mutation(),expected_epoch=3)
        self.assertEqual(len(self.broker.pending),0);self.assertEqual(self.calls,[PROBE])
        self.broker.reset(5);self.broker.attach(self.client,5)
        for body in (PROBE_BODY,mutation()):
            with self.assertRaises(InterfaceEpochMismatch):self.broker.transact(body,expected_epoch=4)
        self.assertEqual(len(self.broker.pending),0);self.assertEqual(self.calls,[PROBE,PROBE])

    def test_retirement_during_dispatch_drops_receipt_as_unknown(self):
        self.callback=lambda:self.broker.reset(5)
        thread,result,_=self.enqueue(mutation())
        self.broker.service_one(self.client,4);thread.join(.2)
        self.assertTrue(result['error'].unknown)
        self.assertFalse(self.broker.available(5))
        self.assertEqual(self.calls,[PROBE,MUTATE])

    def test_wrong_thread_cannot_send(self):
        errors=[]
        def forbidden():
            try:self.broker.service_one(self.client,4)
            except Exception as error:errors.append(error)
        thread=threading.Thread(target=forbidden);thread.start();thread.join(.2)
        self.assertEqual(len(errors),1);self.assertIsInstance(errors[0],RuntimeError)
        self.assertEqual(self.calls,[PROBE])


if __name__=='__main__':unittest.main()
