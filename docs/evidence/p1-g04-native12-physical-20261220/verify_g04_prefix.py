#!/usr/bin/env python3
"""Check an offline G04 prefix without disclosing guest log contents or sending input."""
from pathlib import Path
import argparse
import hashlib
import json
import re

BOOT = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'
START = '2026-12-20T01:08:26Z'
RUNNER, TICK, SUPERVISOR = 6359, 18172235, 5753
N = 'fefe3f0326dd25d039414c1ab922d3ee'
PROMPT = b'skrillex-stock-gpu# '
FLAGS = 'bound=1 card=1 advertised-virgl=1 render-node=1'
DRIVER = f'P1GPU-OBSERVED:{N} {FLAGS}'
PROFILE = [
    'graphics-boot-budget retired-limit=12000000000 call-limit=1650000 requested=12000000000 max-calls=1650000',
    'native-kernel-zstd library=1.5.7 bzimage-bytes=15128968 bzimage-sha256=fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be',
    'profile=16 ram-mib=1536 kernel=15128968 initrd=9015808',
    'virtio-blk mode=ro bytes=3221225472 virtio_mmio.device=512@0xf0000000:5',
    'virtio-blk backend=zstd compressed-bytes=682305938 overlay-file-bytes=0 overlay-cap=0 metadata-workspace-bytes=2653264 original-sha256=32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202',
    'native-presenter open native=720x1280 guest=1280x720 rotation=90 vendor=NVIDIA Corporation renderer=NVIDIA Tegra X1 (rev B) (nvgpu)/integrated cpu_upload=0 readback=0',
    'native-presenter capture=configured trigger=SIGUSR2 pid=6359 rgba_bytes=3686400 physical_panel_observed=false performance_measurement=false',
    'gpu-virgl api=gl egl-device=0 software-test=0 software-renderer=0 borrowed-display=1 connected-scanouts=1 capsets=2 virtio_mmio.device=512@0xf0003000:9',
]


def check(value, why):
    if not value:
        raise ValueError(why)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def read(path, limit):
    check(not path.is_symlink() and path.is_file() and path.stat().st_size <= limit, 'bad input file')
    with path.open('rb') as f:
        data = f.read(limit + 1)
    check(0 < len(data) <= limit, 'invalid size')
    return data


def first_prompt(data):
    check(data.count(PROMPT) == 1, 'not first prompt')
    check(data.endswith((b'\n'+PROMPT, b'\n'+PROMPT+b'\x1b[6n')), 'partial prompt or input already sent')
    rows = data.decode('ascii', 'replace').splitlines()
    markers = [l for l in rows if l.startswith('P1GPU-')]
    expected = ['P1GPU-BEGIN:'+N]
    for stage in ['release','uname','module-hashes','dma-buf-insmod','gpu-insmod']:
        expected += [f'P1GPU-PROBE:{N} stage={stage} {phase}' for phase in ['begin','exit=0']]
    devices = [l for l in markers if l.startswith('P1GPU-DEVICE:')]
    check(len(devices)==1 and re.fullmatch('P1GPU-DEVICE:'+N+
          r' path=/sys/devices/virtio-mmio-cmdline/virtio-mmio\.1/virtio1 driver=(?:\.\./)+bus/virtio/drivers/virtio_gpu features=1[01]+', devices[0]),
          'unexpected driver path or features')
    expected += [devices[0], DRIVER]
    expected += ['P1GPU-SYSFS:/sys/class/drm/'+p for p in
                 ('card0-Virtual-1/device/uevent','card0/device/uevent','card0-Virtual-1/status','card0-Virtual-1/modes')]
    expected += ['P1GPU-DMESG-BEGIN:'+N, 'P1GPU-DMESG-END:'+N, 'P1GPU-DRIVER-PASS:'+N,
                 'P1GPU-SCOPE:driver-load-only guest-rendering-and-presentation-unqualified',
                 'P1GPU-END:'+N]
    check(markers == expected, 'driver sequence')
    status = rows.index('P1GPU-SYSFS:/sys/class/drm/card0-Virtual-1/status')
    modes = rows.index('P1GPU-SYSFS:/sys/class/drm/card0-Virtual-1/modes')
    check(rows[status+1:modes]==['connected'] and rows[modes+1]=='1280x720','connector')
    check(any('renderD128' in t for t in rows[rows.index(DRIVER)+1:status]), 'render node')
    check(rows[-2]==expected[-1], 'trailing text')
    return {'driver_pass': True, 'card': 'card0', 'node': 'renderD128',
            'first_mode': '1280x720', 'advertised_virgl': True, 'first_prompt': True}


def progress(data):
    rows = data.decode('ascii', 'replace').split('\n')[:-1]
    check(all(rows.count(v)==1 for v in PROFILE), 'G04 profile')
    last = (0,0,0)
    count=0
    for line in rows:
        check(not line.startswith(('stop=', 'guest-code-fingerprint ', 'fault-', 'native-presenter close',
                                   'native-presenter error', 'native-presenter capture=failed')), 'terminal prefix')
        if not line.startswith('runtime-stats '):
            continue
        words=line.split()[1:]
        values=dict(x.split('=',1) for x in words)
        check(len(words)==len(values) and values['mode']=='native' and
              values['final']==values['accounting-fault']==values['counter-overflow']=='0' and
              values['clock-valid']=='1' and values['results']==values['calls'], 'runtime accounting')
        curr=tuple(int(values[k]) for k in ('retired','calls','elapsed-ns'))
        check(all(a>b for a,b in zip(curr,last)) and curr[0]<=12000000000 and curr[1]<=1650000, 'progress order')
        last=curr
        count+=1
    check(count>0, 'no complete stats')
    return dict(samples_checked=count,retired=last[0],calls=last[1],elapsed_ns=last[2])


def verify(root, prompt=False):
    check(root.is_dir() and not root.is_symlink(), 'snapshot source')
    snapshot=read(root/'snapshot.json', 65536)
    info=json.loads(snapshot)
    check(info['identity']==dict(runner_pid=RUNNER,runner_starttime=TICK,host_boot_id=BOOT,start_utc=START)
          and info['identity_sha256']=='d8ab548d613464146fa1343f28ecc2206ec6a5c67ea3b744853202652561be09'
          and info['base_url']=='http://172.31.0.2:26412','wrong run')
    check(info['terminal_records']=={'raw_status':None,'end_utc':None,'both_observed':False}
          and not info['terminal_checkpoint'], 'terminal state')
    for when in ('.before','.after'):
        for name,value in [('host-boot-id', BOOT),('runner-pid',str(RUNNER)),('start.utc', START)]:
            check(read(root/(name+when),128)==(value+'\n').encode(),'endpoint identity')
        raw=read(root/('runner-start.stat'+when),2048)
        f=raw.rsplit(b') ',1)[1].split()
        check(raw.split()[0]==str(RUNNER).encode() and int(f[1])==SUPERVISOR and int(f[19])==TICK,'runner identity')
    logs={}
    for name,bound in [('serial.log',1<<20),('runner.log',16<<20),('memory-samples.tsv',128<<10)]:
        data=read(root/name,bound)
        check(info['files'][name]==dict(size=len(data),sha256=digest(data)),'changed snapshot bytes')
        logs[name]=data
    check(b'Linux version 6.8.0-151-generic ' in logs['serial.log'], 'guest release')
    result={'observed_utc':info['observed_utc'],'snapshot_sha256':digest(snapshot),
            'snapshot_atomic':False,'live_owner_checked':False,'guest_3d_confirmed':False,
            'serial':info['files']['serial.log'],'runner':info['files']['runner.log'],
            'runtime':progress(logs['runner.log'])}
    if prompt:
        result['driver']=first_prompt(logs['serial.log'])
    return result


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('snapshot',type=Path)
    p.add_argument('--first-prompt',action='store_true')
    a=p.parse_args()
    print(json.dumps(verify(a.snapshot,a.first_prompt),indent=2))
