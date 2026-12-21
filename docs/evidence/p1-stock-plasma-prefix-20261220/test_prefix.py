"""Temporary synthetic records built from public parser contracts only."""
from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

import check_prefix as c


BOOT, SESSION = c.sources()
with patch.dict(sys.modules, {'check_stock_boot': BOOT}):
    FIX = c.module(c.ROOT/c.STOCK/'test_stock_boot.py',
                   'a17710b9d7f28fcd3a06a8be7a07a09313dde93f8383ce8dbe94229747ff90d7')

HOST = '00000000-0000-4000-8000-000000000001'
GUEST = '00000000-0000-4000-8000-000000000002'
OTHER = '00000000-0000-4000-8000-000000000003'
NONCE = c.digest(b'synthetic nonce')[:32]
ROOT = b'root@skrillex-ubuntu:~# '
AUTO = b'skrillex-ubuntu login: root (automatic login)\r\n'
SUPPORT = (b'KWin Support Information:\nKWin version: 5.27\nOperation Mode: Wayland\n'
           b'Output backend\n==============\nName: DRM\nActive: true\nCompositing is active\n'
           b'Compositing Type: OpenGL\nOpenGL vendor string: Mesa\nOpenGL renderer string: softpipe\n'
           b'OpenGL platform interface: EGL\nMesa version: 24.0\n')


def response():
    env = b'\nPATH\nXDG_RUNTIME_DIR=/run/user/1000\nXDG_SESSION_TYPE=wayland\nWAYLAND_DISPLAY=wayland-0\n'
    boot = (GUEST+'\n').encode()
    props = (b'Id=c1\nUser=1000\nName=p1\nSeat=seat0\nType=wayland\nClass=user\nRemote=no\n'
             b'Active=yes\nState=active\nLeader=30\n')
    data = dict(BOOT=boot, PID1=b'systemd\n', SDDM=b'active\n', LOGIND=props, LOGIN1=b'u 9\n',
                TARGET=b'active\n', SOCKET=b'', PS=b' 40 kwin_wayland\n 50 plasmashell\n',
                KWINBUS=b'u 40\n', SHELLBUS=b'u 50\n', MANAGER=b'1000'+env,
                KWINENV=b'1000 40'+env, SHELLENV=b'1000 50'+env, SUPPORT=SUPPORT, RECHECK=boot)
    nonce = NONCE.encode()
    return (b'\nP1-PLASMA-BEGIN:'+nonce+b'\n'+
            b''.join(data[t]+b'P1-PLASMA-'+t.encode()+b':'+nonce+b':0\n' for t in SESSION.CORE+['RECHECK'])+
            b'P1-PLASMA-END:'+nonce+b'\n')


class Review(unittest.TestCase):
    def setUp(self):
        private = tempfile.TemporaryDirectory(dir=Path(__file__).parent)
        self.addCleanup(private.cleanup)
        self.root = Path(private.name)
        self.build()

    def save(self, name, raw):
        (self.root/name).write_bytes(raw)
        return c.digest(raw)

    def build(self, early=FIX.BOOT36, prompt=AUTO+b'\x1b[?2004h'+ROOT, stage=b'\r\n',
              wire=None, same_boot_prefix=False):
        # Neither the fixture nor the checker contains a guest command.
        owner = dict(host_boot_id=HOST,host_pid=7,host_start_ticks=23,serial_dev=4,serial_ino=5,
                     argv_nul_sha256=c.digest(b'fixture argv'),binary_sha256=c.digest(b'fixture binary'))
        before = early+prompt
        initial = before if same_boot_prefix else early
        ready = before+stage
        whole = ready+(response() if wire is None else wire)
        self.meta = dict(schema='p1-plasma-probe-v1',host_boot_id=HOST,host_pid=7,
                         host_start_ticks=23,guest_boot_id=GUEST,nonce=NONCE,
                         start_monotonic_ns=60,end_monotonic_ns=80,
                         serial_prefix_bytes_before_input=len(before),
                         serial_prefix_sha256_before_input=c.digest(before),
                         serial_sha256=self.save('serial.log',whole))
        stock = dict(schema=BOOT.SCHEMA,records=BOOT.scan(initial,'S36'))
        proof = dict(path='/run/guest_probe.py',sha256=c.PROBE_SHA,bytes=c.PROBE_BYTES,
                     guest_boot_id=GUEST,status=0,monotonic_ns=40)
        self.link = dict(schema='s36-prefix-v1',clock='CLOCK_MONOTONIC',first_input_ns=30,
                         integrity=proof,probe_exit_ns=70,probe_status=0,
                         stock_sha256=self.save('stock.json',c.stdout(stock)))
        for key,data,t in [('boot',initial,10),('prompt',before,20),('ready',ready,50),('reply',whole,65)]:
            self.link[key] = dict(identity=owner.copy(),state='LIVE',monotonic_ns=t,
                                  prefix_bytes=len(data),prefix_sha256=c.digest(data))
        self.receipt()
        try:
            result = SESSION.future(self.root,self.pin)
        except ValueError:
            result = {}
        self.link['session_sha256'] = self.save('session.json',c.stdout(result))

    def receipt(self):
        self.pin = self.save('receipt.json',c.stdout(self.meta))
        self.link['receipt_sha256'] = self.pin

    def seal(self):
        return self.save('link.json',c.stdout(self.link))

    def check(self):
        return c.verify(self.root,self.seal(),self.pin)

    def reject(self):
        with self.assertRaises((ValueError,TypeError)):
            self.check()

    def test_exact_native_outputs(self):
        # Exercise the original public CLI parser for the same synthetic byte count.
        with redirect_stdout(StringIO()) as out, patch.object(sys,'argv',[
                'stock','prefix',str(self.root/'serial.log'),'--plan','S36',
                '--bytes',str(self.link['boot']['prefix_bytes']),
                '--sha256',self.link['boot']['prefix_sha256']]):
            self.assertEqual(BOOT.main(),0)
        self.assertEqual(out.getvalue().encode(),(self.root/'stock.json').read_bytes())
        r = self.check()
        self.assertTrue(r['compatible'])
        self.assertEqual(r['kwin_renderer'],'software')
        self.assertEqual(r['prompt_type'],'automatic_root_then_root_shell')
        self.assertEqual(r['duration_ns'],20)
        self.assertFalse(any(r[k] for k in SESSION.LIMITS))
        for item in (NONCE,HOST,GUEST,'P1-PLASMA-', 'root@','XDG_', 'softpipe'):
            self.assertNotIn(item,json.dumps(r))

    def test_prompt_tail_and_crlf(self):
        for prompt in [ROOT,b'\x1b[32m'+ROOT+b'\x1b[0m',AUTO+ROOT]:
            self.build(prompt=prompt,same_boot_prefix=True,wire=response().replace(b'\n',b'\r\n'))
            result = self.check()
            self.assertEqual(result['prefix_bytes'][0],result['prefix_bytes'][1])
            self.assertEqual(result['prompt_type'].startswith('automatic'),prompt.startswith(AUTO))

    def test_non_root_or_ambiguous_prompt(self):
        for bad in (b'',b'ubuntu login: ',b'(initramfs) ',b'skrillex-stock-gpu# ',b'p1@skrillex-ubuntu:~$ ',
                    b'root@other:~# ',b'text '+ROOT,ROOT+b'\r\n',ROOT+b'\x1b[2J',
                    AUTO+AUTO+ROOT,ROOT+b'\n'+ROOT,b'ubuntu login: \n'+ROOT,
                    AUTO+b'[  1.234567] Kernel panic - not syncing: test\r\n'+ROOT):
            with self.subTest(bad=bad):
                self.build(prompt=bad)
                self.reject()

    def test_wrong_boot_despite_successful_scan(self):
        for early in (FIX.BOOT,FIX.LINUX+FIX.CMD36+FIX.MMIO36,FIX.BOOT36.replace(FIX.MMIO36,b''),
                      FIX.BOOT36.replace(b'IRQ 9.',b'IRQ 7.'),FIX.BOOT36+FIX.ROOT):
            self.build(early=early)
            self.reject()

    def test_staged_bytes_and_framing(self):
        for stage in (NONCE.encode(), FIX.LINUX, FIX.CMD36, b'P1-PLASMA-BEGIN:bad\n', b'login: '):
            self.build(stage=stage)
            self.reject()
        wire = response()
        for altered in (wire[:-1], wire+b'\n', b'echo '+wire, wire+wire,
                        wire.replace(GUEST.encode(),OTHER.encode(),1),
                        wire.replace(b':0\n',b':1\n',1),
                        wire.replace(b'Type=wayland',b'Type=x11')):
            self.build(wire=altered)
            self.reject()

    def test_every_identity_and_prefix(self):
        for stage in ('boot','prompt','ready','reply'):
            for key, value in (('prefix_sha256',c.digest(b'x')),('prefix_bytes',True),('state','DONE')):
                self.build()
                self.link[stage][key] = value
                self.reject()
            for key in self.link[stage]['identity']:
                self.build()
                row = self.link[stage]['identity']
                row[key] = row[key]+1 if type(row[key]) is int else OTHER if key=='host_boot_id' else c.digest(b'x')
                self.reject()
        self.build()
        self.link['prompt']['prefix_bytes'] -= 1
        self.link['prompt']['prefix_sha256'] = c.digest(
            (self.root/'serial.log').read_bytes()[:self.link['prompt']['prefix_bytes']])
        self.reject()

    def test_clock_edges(self):
        for key,value in [('clock','CLOCK_REALTIME'),('first_input_ns',20),('first_input_ns',40),
                          ('probe_exit_ns',60),('probe_exit_ns',80),('probe_status',False)]:
            self.build()
            self.link[key] = value
            self.reject()
        for key,t in [('boot',20),('prompt',30),('ready',40),('ready',60),
                      ('reply',60),('reply',70),('reply',80),('reply',90)]:
            self.build()
            self.link[key]['monotonic_ns'] = t
            self.reject()

    def test_probe_verdict_and_guest_reboot(self):
        for key,val in [('status',1),('status',False),('sha256',c.digest(b'x')),('bytes',c.PROBE_BYTES-1),
                        ('monotonic_ns',30),('monotonic_ns',50),('path','/tmp/other'),('guest_boot_id',OTHER)]:
            self.build()
            self.link['integrity'][key] = val
            self.reject()

    def test_resealed_wrong_receipt(self):
        for key,value in [('host_pid',True),('host_start_ticks',24),('host_boot_id',OTHER),
                          ('guest_boot_id',HOST),('start_monotonic_ns',50),('end_monotonic_ns',70),
                          ('serial_prefix_sha256_before_input',c.digest(b'wrong'))]:
            self.build()
            self.meta[key] = value
            self.receipt()
            if key != 'serial_prefix_sha256_before_input':
                try:
                    result = SESSION.future(self.root,self.pin)
                except ValueError:
                    result = {}
                self.link['session_sha256'] = self.save('session.json',c.stdout(result))
            self.reject()

    def test_external_pins_and_altered_stdout(self):
        bad = c.digest(b'incorrect')
        for link,receipt in [(bad,self.pin),(self.seal(),bad)]:
            with self.assertRaises(ValueError):
                c.verify(self.root,link,receipt)
        for key in ('session','stock'):
            self.build()
            filename = key+'.json'
            raw = (self.root/filename).read_bytes()
            self.link[key+'_sha256'] = self.save(filename,raw+b' ')
            self.reject()
        for blob in (b'{"x":0,"x":1}',b'{"y":1.0}',b'{"z":NaN}'):
            with self.assertRaises(ValueError):
                c.parse(blob)

    def test_cli_failure_has_no_fragments(self):
        self.save('serial.log',b'PRIVATE_SYNTHETIC')
        with redirect_stdout(StringIO()) as out,patch.object(sys,'argv',[
                'check',str(self.root),'--link-sha256',self.seal(),'--receipt-sha256',self.pin]):
            self.assertEqual(c.main(),2)
        self.assertEqual(json.loads(out.getvalue()),{'compatible':False})


if __name__ == '__main__':
    unittest.main()
