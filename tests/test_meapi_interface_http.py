# SPDX-License-Identifier: GPL-2.0-only
"""Loopback-only HTTP contract tests with a synthetic non-USB owner."""
import http.client
import json
import socket
import struct
import sys
import threading
import time
import unittest
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_http import GatewayView,start_gateway,stop_gateway
from meapi_interface import InterfaceBroker,PROBE_BODY,PROBE,MAGIC,ABI,request_command
from test_meapi_interface import probe_reply,reply,mutation


class InterfaceHTTP(unittest.TestCase):
    def setUp(self):
        self.view=GatewayView();self.view.reset(7);self.view.connected(7)
        self.broker=InterfaceBroker(timeout=.1);self.broker.reset(7);self.view.interface=self.broker
        self.stop=threading.Event();self.ready=threading.Event();self.calls=[];self.delay=0
        outer=self
        class FakeOwner:
            def interface_exchange(self,body):
                command=request_command(body);outer.calls.append((command,threading.get_ident()))
                if command==PROBE:return probe_reply()
                if outer.delay:time.sleep(outer.delay)
                return reply(command,7)
        self.owner=FakeOwner()
        def worker():
            self.broker.attach(self.owner,7);self.ready.set()
            while not self.stop.is_set():
                self.broker.service_one(self.owner,7);self.stop.wait(.002)
        self.worker=threading.Thread(target=worker);self.worker.start()
        self.assertTrue(self.ready.wait(.5))
        self.server,self.thread=start_gateway(0,self.view)

    def tearDown(self):
        self.stop.set();self.worker.join(.5);self.broker.reset(8)
        stop_gateway(self.server,self.thread)
        self.assertFalse(self.worker.is_alive())

    def request(self,body=PROBE_BODY,*,method='POST',path='/api/interface',override=None,extra=()):
        headers={'Host':self.server.authority,'Origin':'http://'+self.server.authority,
            'Content-Type':'application/octet-stream','X-Exoboot-Interface':'1','Content-Length':str(len(body)),
            'X-Exoboot-Gateway-Epoch':'7'}
        for key,value in (override or {}).items():
            if value is None:headers.pop(key,None)
            else:headers[key]=value
        connection=http.client.HTTPConnection('127.0.0.1',self.server.server_port,timeout=2)
        try:
            connection.putrequest(method,path,skip_host=True)
            for key,value in list(headers.items())+list(extra):connection.putheader(key,value)
            connection.endheaders(body)
            response=connection.getresponse()
            return response.status,dict(response.getheaders()),response.read()
        finally:connection.close()

    def test_exact_binary_response_on_existing_owner(self):
        status,headers,data=self.request()
        self.assertEqual(status,200);self.assertEqual(data,probe_reply())
        self.assertEqual(headers['Content-Type'],'application/octet-stream')
        self.assertEqual(headers['X-Exoboot-Gateway-Epoch'],'7')
        self.assertEqual(headers['Cache-Control'],'no-store')
        self.assertNotIn('Access-Control-Allow-Origin',headers)
        self.assertEqual([n for n,_ in self.calls],[PROBE,PROBE])
        self.assertEqual({ident for _,ident in self.calls},{self.worker.ident})
        self.assertTrue(self.view.status()['capabilities']['interface'])

    def test_origin_host_type_length_and_only_endpoint(self):
        for override,expected in (({'Origin':None},403),({'Origin':'null'},403),
            ({'Origin':'https://other.invalid'},403),({'Host':'localhost:'+str(self.server.server_port)},403),
            ({'Sec-Fetch-Site':'cross-site'},403),({'Content-Type':'text/plain'},400),
            ({'X-Exoboot-Interface':None},400),({'Content-Length':'481'},400),
            ({'Content-Length':'012'},400),({'Content-Length':None},400),({'Transfer-Encoding':'chunked'},400)):
            with self.subTest(override=override):self.assertEqual(self.request(override=override)[0],expected)
        self.assertEqual(self.request(extra=(('Host',self.server.authority),))[0],403)
        self.assertEqual(self.request(extra=(('Content-Length','12'),))[0],400)
        self.assertEqual(self.request(method='GET',body=b'',override={'Content-Length':'0'})[0],405)
        self.assertNotEqual(self.request(path='/api/interface?command=1')[0],200)
        self.assertEqual(self.calls,[(PROBE,self.worker.ident)])

    def test_not_a_general_signing_proxy(self):
        for body in (struct.pack('<3I',0x205,1,1),struct.pack('<3I',0x209,4,1),PROBE_BODY+b'x',b'x'*481):
            self.assertEqual(self.request(body)[0],400)
        self.assertEqual(self.calls,[(PROBE,self.worker.ident)])

    def test_epoch_header_binds_intent_to_the_current_worker_before_dispatch(self):
        # Only the initial capability handshake may omit the epoch.
        self.assertEqual(self.request(override={'X-Exoboot-Gateway-Epoch':None})[0],200)
        before=list(self.calls)
        for body in (PROBE_BODY,mutation()):
            code,headers,_=self.request(body,override={'X-Exoboot-Gateway-Epoch':'6'})
            self.assertEqual(code,409);self.assertEqual(headers['X-Exoboot-Outcome'],'not-sent')
        self.assertEqual(self.request(mutation(),override={'X-Exoboot-Gateway-Epoch':None})[0],400)
        for epoch in ('','07','+7','-1','7.0','18446744073709551616','7, 7'):
            self.assertEqual(self.request(override={'X-Exoboot-Gateway-Epoch':epoch})[0],400)
        self.assertEqual(self.request(extra=(('X-Exoboot-Gateway-Epoch','7'),))[0],400)
        self.assertEqual(self.calls,before)
        # Parsing an old browser body before reconnect cannot admit it afterward.
        self.broker.reset(8)
        code,headers,_=self.request(mutation())
        self.assertEqual(code,409);self.assertEqual(headers['X-Exoboot-Outcome'],'not-sent')
        self.assertEqual(self.calls,before)

    def test_queued_deadline_is_not_sent(self):
        self.stop.set();self.worker.join(.5)
        code,headers,_=self.request(mutation())
        self.assertEqual(code,503);self.assertEqual(headers['X-Exoboot-Outcome'],'not-sent')
        self.assertEqual(self.calls,[(PROBE,self.worker.ident)])

    def test_sent_mutation_timeout_is_unknown(self):
        self.delay=.18
        code,headers,body=self.request(mutation())
        self.assertEqual(code,503);self.assertEqual(headers['X-Exoboot-Outcome'],'unknown')
        self.assertIn('no automatic retry',json.loads(body)['error'])
        time.sleep(.1)
        self.assertEqual([n for n,_ in self.calls],[PROBE,4])

    def test_short_body_is_rejected_without_owner_call(self):
        connection=http.client.HTTPConnection('127.0.0.1',self.server.server_port,timeout=2)
        try:
            connection.putrequest('POST','/api/interface')
            for key,value in (('Origin','http://'+self.server.authority),('Content-Type','application/octet-stream'),
                              ('X-Exoboot-Interface','1'),('Content-Length','12')):connection.putheader(key,value)
            connection.endheaders(b'1234');connection.sock.shutdown(socket.SHUT_WR)
            response=connection.getresponse();self.assertEqual(response.status,400);response.read()
        finally:connection.close()
        self.assertEqual(self.calls,[(PROBE,self.worker.ident)])

    def test_legacy_or_demo_has_no_interface_capability(self):
        self.broker.reset(8)
        self.assertFalse(self.view.status()['capabilities']['interface'])
        code,headers,_=self.request(override={'X-Exoboot-Gateway-Epoch':'8'})
        self.assertEqual(code,503);self.assertEqual(headers['X-Exoboot-Outcome'],'not-sent')


if __name__=='__main__':unittest.main()
