#!/usr/bin/env python3
"""Local closure/provenance fixtures; never runs full archive mode or hardware."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / 'tools/p1/export_closed_s35.sh'
source = SCRIPT.read_text()
launcher = (ROOT / 'tools/p1/launch_stock_compressed_s35.sh').read_text()
old = (ROOT / 'tools/p1/export_closed_s34.sh').read_text()
sha = lambda data: hashlib.sha256(data).hexdigest()
cases = []


def pin(name, text=source):
    return re.search('^' + name + '=(.*)$', text, re.M).group(1)


def fn(name):
    return (re.search('^' + name + r'\(\) \{.*\}$', source, re.M)
            or re.search('^' + name + r'\(\) \{\n.*?^\}', source, re.M | re.S)).group()


subprocess.run(['sh', '-n', SCRIPT], check=True)
plan = subprocess.run(['sh', SCRIPT, 'plan'], capture_output=True, text=True, check=True)
assert 's35-final-01.tar.gz' in plan.stdout and 'supply archive RAW END_UTC' in plan.stdout
assert pin('RAW') == pin('END') == ''
cases.append('plan-keeps-unknown-outcome')
assert pin('LAUNCHER_SHA') == sha((ROOT / 'tools/p1/launch_stock_compressed_s35.sh').read_bytes())
for name in ('SOURCE', 'SOURCE_TREE', 'RUNTIME_SHA', 'MANIFEST_SHA'):
    assert pin(name) == pin(name, launcher)
cases.append('native09-pins-match-actual-launcher')
# Archive writing and source limits remain the reviewed S34 tail, with only
# sample/output names changed. No target pipeline or full archive mode runs.
tail = source[source.index('for dir in "$D" "$S"; do'):]
tail = tail.replace('S35', 'S34').replace('s35', 's34').replace('sample-35', 'sample-34')
tail = tail.replace('fail changed_s34', 'fail changed_predecessor')
assert tail == old[old.index('for dir in "$D" "$S"; do'):]
cases.append('reviewed-archive-pipeline-and-bounds-unchanged')

helpers = '\n'.join(fn(name) for name in ('regular', 'value', 'sha', 'source_provenance'))
cow = fn('cow_ready').replace("' /proc/mounts", "' \"$MOUNTS\"")
closed = fn('closed').replace('"/proc/$pid"', '"$PROC/$pid"')
assert closed != fn('closed') and cow != fn('cow_ready')
owners = {'runner-pid': '24167', 'supervisor-pid': '24001',
          'memory-observer.pid': '24168', 'launcher-pid': '24000'}
END = '2026-12-19T14:42:15Z'  # Synthetic fixture; no observed S35 end is claimed.
completion = {'schema': 'p1-s35-completion-v1', 'runner_raw_status': 3,
              'guest_acceptance_claimed': False, 'kde_claimed': False,
              'frame_evidence': 'raw native-presenter producer/consumer lines in runner.log'}
variants = ('valid', *owners, 'missing-end', 'missing-status', 'wrong-status',
            'wrong-stat-pid', 'wrong-starttime', 'wrong-boot', 'missing-completion',
            'wrong-completion-status', 'completion-kde', 'wrong-marker',
            'runtime-changed', 'manifest-changed', 'manifest-wrong-source',
            'launcher-changed', 'final-inputs-changed', 'cow-inode-changed',
            'cow-readonly', 'cow-wrong-filesystem')
with tempfile.TemporaryDirectory(prefix='s35-export-offline-') as temporary:
    root = Path(temporary)
    for mode in variants:
        d = root / mode
        s, mount, proc = d / 'sample-35', d / 'cow/tmpfs', d / 'proc'
        for path in (s, mount, proc):
            path.mkdir(parents=True)
        runtime = d / 'runtime'; runtime.write_bytes(b'synthetic runtime\n')
        manifest = json.dumps({'skrillex_commit': pin('SOURCE'), 'skrillex_tree': pin('SOURCE_TREE'),
                               'synthetic_fixture': True}, indent=2) + '\n'
        records = owners | {'host-boot-id': pin('BOOT'), 'start.utc': '2026-12-19T13:42:15Z',
                            'raw-status': '3', 'end.utc': END,
                            'runner-start.stat': '24167 (synthetic fixture) ' + ' '.join(
                                ['S'] + ['0'] * 18 + ['14055166'] + ['0'] * 3),
                            'completion.json': json.dumps(completion, separators=(',', ':')),
                            'supervisor.stdout': 'S35_COMPLETE raw_status=3',
                            'launcher.sha256': pin('LAUNCHER_SHA')}
        for name, value in records.items():
            (s / name).write_text(value + '\n')
        (s / 'launcher.sh').write_bytes((ROOT / 'tools/p1/launch_stock_compressed_s35.sh').read_bytes())
        (s / 'runtime-manifest.json').write_text(manifest)
        inode = subprocess.check_output(['stat', '-c', '%d:%i', str(mount)])
        (s / 'cow-mount.inode').write_bytes(inode)
        inputs = [(sha(runtime.read_bytes()), str(runtime)),
                  (pin('LOADER_SHA', launcher), '/run/p0/p1-a6a743/egl/lib/ld-linux-aarch64.so.1'),
                  (pin('KERNEL_SHA', launcher), '/run/p0/p1-a6a743/s30/vmlinuz-6.8.0-151-generic'),
                  (pin('INITRD_SHA', launcher), '/run/p0/p1-stock-amd64v1-s32-01/initrd.img'),
                  (pin('BASE_SHA', launcher), '/run/p0/p1-proshka-s31-01/base/ubuntu-desktop.skrz')]
        (s / 'final-inputs.sha256').write_text(''.join(f'{digest}  {name}\n' for digest, name in inputs))
        mounts = d / 'mounts'; mounts.write_text(f'p1-s35-cow {mount} tmpfs rw,nosuid,nodev,noexec 0 0\n')
        env = dict(os.environ, S=str(s), R=str(runtime), PROC=str(proc), MOUNTS=str(mounts),
                   COW_MOUNT=str(mount), COW_FS='1021994:4096:32768', RAW='3', END=END,
                   BOOT=pin('BOOT'), SOURCE=pin('SOURCE'), SOURCE_TREE=pin('SOURCE_TREE'),
                   RUNTIME_SHA=sha(runtime.read_bytes()), MANIFEST_SHA=sha(manifest.encode()),
                   LAUNCHER_SHA=pin('LAUNCHER_SHA'))
        if mode in owners: (proc / owners[mode]).mkdir()
        elif mode.startswith('missing-'):
            (s / {'missing-end': 'end.utc', 'missing-status': 'raw-status',
                  'missing-completion': 'completion.json'}[mode]).unlink()
        elif mode == 'wrong-status': (s / 'raw-status').write_text('124\n')
        elif mode == 'wrong-stat-pid': (s / 'runner-start.stat').write_text(records['runner-start.stat'].replace('24167', '24166', 1) + '\n')
        elif mode == 'wrong-starttime': (s / 'runner-start.stat').write_text(records['runner-start.stat'].replace('14055166', '14055167') + '\n')
        elif mode == 'wrong-boot': (s / 'host-boot-id').write_text('another-boot\n')
        elif mode in ('wrong-completion-status', 'completion-kde'):
            changed = completion | ({'runner_raw_status': 124} if mode == 'wrong-completion-status' else {'kde_claimed': True})
            (s / 'completion.json').write_text(json.dumps(changed, separators=(',', ':')) + '\n')
        elif mode == 'wrong-marker': (s / 'supervisor.stdout').write_text('S35_COMPLETE raw_status=0\n')
        elif mode == 'runtime-changed': runtime.write_bytes(b'changed\n')
        elif mode == 'manifest-changed': (s / 'runtime-manifest.json').write_text('{}\n')
        elif mode == 'manifest-wrong-source':
            changed = manifest.replace(pin('SOURCE'), '0' * 40)
            (s / 'runtime-manifest.json').write_text(changed); env['MANIFEST_SHA'] = sha(changed.encode())
        elif mode == 'launcher-changed': (s / 'launcher.sh').write_bytes(b'changed\n')
        elif mode == 'final-inputs-changed': (s / 'final-inputs.sha256').write_text('wrong\n')
        elif mode == 'cow-inode-changed': (s / 'cow-mount.inode').write_text('1:2\n')
        elif mode == 'cow-readonly': mounts.write_text(f'p1-s35-cow {mount} tmpfs ro,nosuid,nodev,noexec 0 0\n')
        elif mode == 'cow-wrong-filesystem': env['COW_FS'] = 'deadbeef:4096:32768'
        busy = d / 'busybox-fixture'
        busy.write_text('''#!/bin/sh
if [ "$1" = id ]; then printf '0\n'
elif [ "$1" = uname ]; then printf 'aarch64\n'
elif [ "$1" = cat ] && [ "$2" = /proc/sys/kernel/random/boot_id ]; then printf '%s\n' "$BOOT"
elif [ "$1" = stat ] && [ "$2" = -f ]; then printf '%s\n' "$COW_FS"
elif [ "$1" = stat ] && [ "$3" = '%u:%a' ]; then printf '0:700\n'
elif [ "$1" = stat ] && [ "$3" = '%u:%h' ]; then printf '0:'; stat -c %h "$4"
else exec "$@"; fi
''')
        busy.chmod(0o700); env['B'] = str(busy)
        result = subprocess.run(['sh', '-c', helpers + '\n' + cow + '\n' + closed + '\nclosed'],
                                env=env, capture_output=True, text=True, timeout=5)
        assert result.returncode == (0 if mode == 'valid' else 1), (mode, result.returncode, result.stderr)
        cases.append('closure-' + mode)
print(json.dumps({'schema': 'p1-s35-export-offline-v1', 'passed': len(cases), 'cases': cases,
                  'exporter_sha256': sha(SCRIPT.read_bytes()), 'test_sha256': sha(Path(__file__).read_bytes()),
                  'target_export_execution': False, 'closure_observed': False,
                  'scope': 'Plan, exact native09 pins, unchanged reviewed archive tail and isolated closure/provenance/mount fixtures only.'}, indent=2))
