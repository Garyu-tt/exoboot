#!/usr/bin/env python3
"""Parser-only checks. No external files except this generated observer source."""
import datetime as dt
import hashlib
import json
from pathlib import Path
import sys
import types
import unittest


def offline(event,args):
    if event.startswith(('socket.','subprocess.','urllib.')) or event in ('os.system','os.exec','os.spawn'):
        raise AssertionError('external access blocked')


sys.addaudithook(offline)
EXPECTED = '668d6505347a2dc53bdfe00ae6d9be37d4e4d26980d940da56731ae061be9ea2'
HEADER = b'graphics-boot-budget retired-limit=12000000000 call-limit=1650000 requested=12000000000 max-calls=1650000\nhosted-layout=installed1280 installer-capable=0 ram-mib=1280 mapped=1342177280 e820-ram=1341784064 kernel=15128968 initrd=9015808 initrd-at=4fb66000\nvirtio-blk mode=ro bytes=3221225472 virtio_mmio.device=512@0xf0000000:5\nvirtio-blk backend=zstd compressed-bytes=682305938 overlay-file-bytes=0 overlay-cap=0 metadata-workspace-bytes=2653264 original-sha256=32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202\nnative-presenter view=hoag-virtual-v1 virtual=1280x720 flip_y=1 filter=linear-full-nearest-crop\nnative-presenter open native=720x1280 guest=1280x720 rotation=0 vendor=NVIDIA Corporation renderer=NVIDIA Tegra X1 (rev B) (nvgpu)/integrated cpu_upload=0 readback=0\n'
if 'WRAPPER' not in globals():
    WRAPPER=Path(__file__).with_name('observe_g11.py').read_bytes()
if hashlib.sha256(WRAPPER).hexdigest()!=EXPECTED:
    raise ValueError('observer digest')
m=types.ModuleType('fixture')
m.__file__=str(Path(__file__).with_name('observe_g11.py'))
exec(compile(WRAPPER,'fixture','exec'),m.__dict__)


def unique(items):
    result=dict(items)
    if len(result)!=len(items):
        raise ValueError('duplicate')
    return result


class Checks(unittest.TestCase):
    def test_installed_layout(self):
        # The same bzImage loaded a 38,792,704-byte expanded initrd at
        # 0x4df01000. Rounding up to pages yields the top of the last bank.
        top = 0x4df01000 + ((38792704 + 4095) & ~4095)
        self.assertEqual(top, (1280+4) << 20)
        self.assertEqual(top - ((9015808 + 4095) & ~4095), 0x4fb66000)
        self.assertEqual(1280 << 20, 1342177280)
        self.assertEqual((1280 << 20)-0x60000, 1341784064)
        self.assertEqual(m.PLAN['hosted_layout'], 'installed1280')
        self.assertEqual(m.PLAN['argv_nul_bytes'], 779)
        self.assertEqual(m.PLAN['argv_nul_sha256'],'e934119d1462ff0e4f7a541caae6317910136855302267ab070fb413770d3264')
        self.assertEqual(m.PLAN['sample'],'/run/p0/p1-stock-gpu-g11-01/sample-g11')
        self.assertEqual(m.PLAN['runtime_path'],'/run/p0/p1-native18-physical-01/linux_direct16')
        self.assertEqual(m.PLAN['runtime'],'Native18')
        self.assertEqual(m.PLAN['disk'],'ro')
        self.assertFalse(m.PLAN['installer_capable'] or m.PLAN['cow'])

    def test_geometry(self):
        self.assertTrue(m.header_matches(HEADER))
        for pair in [(b'flip_y=1',b'flip_y=0'),(b'rotation=0',b'rotation=90'),
                     (b'ram-mib=1280',b'ram-mib=1536'),
                     (b'overlay-cap=0',b'overlay-cap=1'),(b'mode=ro',b'mode=rw'),
                     (b'max-calls=1650000',b'max-calls=1650001'),
                     (b'requested=12000000000',b'requested=8000000000')]:
            self.assertFalse(m.header_matches(HEADER.replace(*pair)))
        self.assertFalse(m.header_matches(HEADER+m.VIEW+b'\n'))
        self.assertFalse(m.header_matches(HEADER.replace(m.OPEN,b'\n'+m.OPEN)))

    def test_owner_floor(self):
        base=types.SimpleNamespace(unique_pairs=unique)
        obj=dict(schema='p1-g11-http-identity-v1',host_boot_id=m.BOOT,runner_pid=3500000,
                 runner_starttime=m.G10_SERVER_TICK+1,
                 start_utc=(m.utc_stamp(m.G10_END)+dt.timedelta(seconds=1)).strftime('%Y-%m-%dT%H:%M:%SZ'))
        raw=json.dumps(obj).encode()
        owner=m.identity(raw,base)
        self.assertEqual(m.G10_SERVER_TICK,26522272)
        self.assertEqual(m.BASE_URL.rsplit(':',1)[1],'26419')
        self.assertEqual((m.INTERVAL,m.MAX_CALLS,m.WALL),(60,405,24300))
        self.assertTrue({18722,20305,20312,20368,1787,1849}<=set(m.PREVIOUS_PIDS))
        contract=m.contract(raw,owner,WRAPPER)
        self.assertEqual(contract['g10_requests_sha256'],m.G10['requests'])
        self.assertEqual(contract['g10_snapshot_sha256'],m.G10['snapshot'])
        self.assertEqual(contract['g10_closure_sha256'],m.G10['closure_sha256'])
        self.assertEqual(contract['expected_guest_nonce'],m.G10['nonce'])
        self.assertEqual(contract['expected_guest_nonce'],'ebb0ce533bea77b85395bcf73884d3da')
        self.assertEqual(m.G10['stat_bytes'],258)
        self.assertEqual(contract['schema'],'p1-g11-observation-loop-v1')
        for field,val in ([('runner_pid',x) for x in m.PREVIOUS_PIDS]+[
                ('start_utc',m.G10_END),('start_utc','2026-12-19T23:59:59Z'),
                ('runner_starttime',m.G10_SERVER_TICK),('runner_starttime',True),
                ('runner_pid',True),('host_boot_id','other'),('schema','p1-g10-http-identity-v1')]):
            with self.assertRaises(ValueError):
                m.identity(json.dumps({**obj,field:val}),base)
        with self.assertRaises(ValueError):
            m.identity(b'{"runner_pid":1,'+raw[1:],base)

    def test_exit_domains(self):
        parser=types.SimpleNamespace(IDENTITY={'start_utc':'2100-01-01T00:00:00Z'},
                                     token=lambda b:b.decode().strip(),decimal=lambda v,_:int(v))
        for code in (0,3,143):
            msg=dict(schema='p1-g11-completion-v1',runner_raw_status=code,
                     xorg_claimed=False,kde_claimed=False,panel_claimed=False)
            tr={'raw-status':f'{code}\n'.encode(),'end.utc':b'2100-01-01T00:03:00Z\n',
                'completion.json':json.dumps(msg).encode()}
            self.assertEqual(m.terminal_records(parser,tr),dict(raw_status=code,
                end_utc='2100-01-01T00:03:00Z',both_observed=True))
            self.assertFalse(m.terminal_records(parser,{'raw-status':tr['raw-status']})['both_observed'])
            for change in (dict(runner_raw_status=True),dict(runner_raw_status=code+1),
                           dict(schema='p1-g10-completion-v1'),dict(xorg_claimed=True)):
                tr['completion.json']=json.dumps({**msg,**change}).encode()
                with self.assertRaises(ValueError):
                    m.terminal_records(parser,tr)


if __name__=='__main__':
    unittest.main()
