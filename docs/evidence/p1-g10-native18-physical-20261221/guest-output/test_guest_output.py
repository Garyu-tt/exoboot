"""Replay the published client checks with synthetic prefixes and regenerated echoes."""
import os
from pathlib import Path
import re
from types import SimpleNamespace
import unittest

import check_guest_output as a


def fixture(files,image,key):
    _,src,b,command = a.derive(files,image,key)
    boot = SimpleNamespace(PROMPT=b'skrillex-stock-gpu# ',binding=b)
    xorg = SimpleNamespace(ready=SimpleNamespace(**a.selected(src['verify_'+key+'_readiness.py'],
        'QUERY after_prompt',boot=boot)),QUERY=b'\x1b[6n')
    error = b'x'*6666
    capture = SimpleNamespace(**a.selected(src['collect_'+key+'_capture.py'],
        'FIXTURE GUEST_ROOT X11 DEVICE_ROWS ELF_ROWS SEAL_ROWS lines verified_help guest_evidence',
        binding=b, NONCE=b.NONCE, re=re, require=a.need, digest=a.digest, HELP_STDERR=a.digest(error)))
    defs = a.selected(src['verify_'+key+'_client_interval.py'],'clients CLIENTS SEALS PROMPT',
                      boot=boot,xorg=xorg,capture=capture,re=re,digest=a.digest,check=a.need)
    nonce = b.NONCE
    tty = defs['PROMPT']
    directory = capture.GUEST_ROOT
    gpu = capture.FIXTURE
    details = f' nonce={nonce} records={directory}'
    rows = [f'P1GPU-OBSERVED:{gpu} bound=1 card=1 advertised-virgl=1 render-node=1',
            'P1GPU-DRIVER-PASS:'+gpu,'P1GPU-END:'+gpu,'skrillex-stock-gpu# synthetic',
            'G02_GUEST_READINESS_BEGIN'+details,*capture.DEVICE_ROWS,*capture.ELF_ROWS]
    for stream,body in [('stdout',b''),('stderr',error)]:
        rows.extend([f'G02_XORG_HELP_STREAM stream={stream} bytes={len(body)}',
                     f'{a.digest(body)}  {directory}/Xorg-help.{stream}',body.decode(),
                     f'G02_XORG_HELP_STREAM_END stream={stream}'])
    rows.extend(['G02_XORG_HELP_STATUS status=0 timeout_guest_seconds=60',
                 'G02_GUEST_READINESS_COMPLETE'+details+' server_started=false frame_claimed=false original_root_writable=false',
                 key.upper()+'_XORG_SEALED',*capture.SEAL_ROWS,
                 f'G02_XORG_START_DISPATCHED nonce={nonce} records={capture.X11} ready=false frame_claimed=false',
                 'G02_STATUS_BEGIN','0','G02_STATUS_READY nonce='+nonce,'G02_STATUS_END'])
    ready = ('\r\n'.join(rows)+'\r\n').encode()+tty
    echo = command[:71]+b'\r\r\n'+command[71:-1]+b'\r\n'
    marker = (f'G02_XORG_CLIENT_DISPATCHED nonce={nonce} display=:0 vt=2 authenticated_xdpyinfo=0 '
              f'records={capture.X11}/clients-01 frame_claimed=false\r\n').encode()
    exit_row = (f'G02_XMESSAGE_EXIT nonce={nonce} status=0 records={capture.X11}/clients-01 '
                'frame_claimed=false\r\n').encode()
    return SimpleNamespace(ready=ready, echo=echo, seal=defs['SEALS'], marker=marker,exit=exit_row,
                           tail=echo+defs['SEALS']+marker+tty,check=defs['clients'],capture=capture)


class Output(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        files,cpio = a.inputs(Path(os.environ['EVIDENCE']),Path(os.environ['G02_CPIO']))
        cls.examples = {k:fixture(files,cpio,k) for k in a.RUN}

    def pairs(self):
        for name,other in [('g09','g10'),('g10','g09')]:
            yield self.examples[name],self.examples[other]

    def test_exact_dispatch_scoped(self):
        for f,_ in self.pairs():
            proof = f.check(f.ready+f.tail,f.ready,0)
            self.assertEqual(proof,dict(display=0,vt=2,authenticated_xdpyinfo_status=0,
                                        xmessage_supervisor_dispatched=True,xmessage_execution_verified=False))
            self.assertNotIn('xmessage_exit_status',proof)

    def test_dispatch_cannot_be_echoed_or_truncated(self):
        for f,_ in self.pairs():
            for replacement in (b'echo '+f.marker,b'skrillex-stock-gpu# '+f.marker,
                                f.marker+f.marker,f.marker[:-2],b''):
                with self.assertRaises(ValueError):
                    f.check(f.ready+f.tail.replace(f.marker,replacement),f.ready,0)

    def test_exit_is_not_a_serial_witness(self):
        for f,other in self.pairs():
            for extra in (f.exit,b'echo '+f.exit,other.exit,f.exit[:-1],b'0\r\n'):
                with self.assertRaises(ValueError):
                    f.check(f.ready+f.tail+extra,f.ready,0)
            # Even the lower-level marker collector does not infer a process exit.
            summary = f.capture.guest_evidence(f.ready+f.tail+b'\r\n'+f.exit)
            self.assertFalse(summary['xmessage_execution_verified'])
            self.assertNotIn('xmessage_exit_status',summary)

    def test_mixed_runs_and_reused_command(self):
        for f,other in self.pairs():
            for tail in (other.tail,f.tail.replace(f.echo,other.echo),f.tail.replace(f.seal,other.seal),
                         f.tail.replace(f.marker,other.marker),f.tail.replace(f.echo,b''),
                         f.tail.replace(f.seal,f.seal+f.seal)):
                with self.assertRaises(ValueError):
                    f.check(f.ready+tail,f.ready,0)

    def test_wrong_screen_or_status(self):
        for f,_ in self.pairs():
            for old,new in ((b'xdpyinfo=0',b'xdpyinfo=1'),(b'vt=2',b'vt=1'),
                            (b'display=:0',b'display=:1'),(b'frame_claimed=false',b'frame_claimed=true')):
                with self.assertRaises(ValueError):
                    f.check(f.ready+f.tail.replace(old,new),f.ready,0)


if __name__=='__main__':
    unittest.main()
