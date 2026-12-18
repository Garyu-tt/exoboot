#!/usr/bin/env python3
"""Pin the reviewable command after preparation, without starting the guest."""
from pathlib import Path
import hashlib
import json
import os
import re
import subprocess

D = Path('/srv/mirbi/memory/projects/p1-a6a743/stock-desktop-hosted-01')
record = json.loads((D / 'prepare-r2-result.json').read_text())
assert record['status'] == 'READY_FOR_REVIEW_WHOLE_GUEST_NOT_STARTED'
assert not (D / 'run-plan.json').exists()
assert not (D / 'run-01').exists()

def digest(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as f:
        for b in iter(lambda: f.read(4 * 1024 * 1024), b''):
            h.update(b)
    return h.hexdigest()

env = dict(os.environ)
for key in ('LD_PRELOAD', 'LD_AUDIT', 'DISPLAY', 'WAYLAND_DISPLAY'):
    env.pop(key, None)
env.update(record['runtime_environment'])
binary = D / 'runtime/bin/ld16-reference-net-gpu-zstd'
roots = [binary, D / 'runtime/lib/libvirglrenderer.so.1']
roots += [Path(p) for p in record['selected_dependencies'] if '.so' in Path(p).name]
closure = set(roots)
ldd_records = []
for index, p in enumerate(roots):
    r = subprocess.run(['/usr/bin/ldd', str(p)], capture_output=True, env=env, timeout=30)
    assert r.returncode == 0 and b'not found' not in r.stdout, (str(p), r.stderr)
    (D / ('closure-ldd-' + str(index).zfill(2) + '.stdout')).write_bytes(r.stdout)
    (D / ('closure-ldd-' + str(index).zfill(2) + '.stderr')).write_bytes(r.stderr)
    ldd_records.append({'path': str(p), 'exit_code': r.returncode,
                        'stdout_sha256': hashlib.sha256(r.stdout).hexdigest()})
    for line in r.stdout.decode().splitlines():
        found = re.search(r'(?:=>\s+|^\s*)(/[^ ]+)\s+\(', line)
        if found:
            closure.add(Path(found.group(1)))
closure.update(Path(p) for p in record['selected_dependencies'])
files = []
for p in sorted(closure):
    files.append({'path': str(p), 'resolved': str(p.resolve()),
                  'bytes': p.stat().st_size, 'sha256': digest(p)})
for name, entry in record['inputs'].items():
    p = Path(entry['destination'])
    assert p.stat().st_size == entry['bytes'] and digest(p) == entry['sha256']
    files.append({'path': str(p), 'bytes': entry['bytes'], 'sha256': entry['sha256']})
disk = record['inputs']['ubuntu-desktop.ext4']
command = [str(binary), record['inputs']['vmlinuz-6.8.0-151-generic']['destination'],
           record['inputs']['initrd.img-6.8.0-151-generic']['destination'],
           '1536', '8000000000', 'reference', '--extended-boot-budget', '--profile16',
           '--native-kernel-zstd', '--rng-seed-host', '--rtc-host', '--net-user',
           '--gpu-virgl=gl', '--gpu-software-test', '--max-calls=1100000',
           '--progress=4000000', '--disk-rw=' + disk['destination'], '--serial-stdin',
           '--cmdline=' + record['cmdline']]
plan = {'schema': 'p1-stock-ubuntu-full-os-first-hosted-plan-v1',
        'source_commit': record['source_commit'], 'source_tree': record['source_tree'],
        'binary_sha256': record['runtime_files']['bin/ld16-reference-net-gpu-zstd']['sha256'],
        'preparation_receipt_sha256': digest(D / 'prepare-r2-result.json'),
        'supervisor_sha256': digest(D / 'run_stock_desktop.py'),
        'argv': command, 'environment': record['runtime_environment'],
        'wall_bound_seconds': 7200, 'termination_grace_seconds': 5,
        'retired_bound': 8000000000, 'call_bound': 1100000, 'ram_mib': 1536,
        'mutable_disk': disk['destination'],
        'source_disk': {'path': disk['source'], 'sha256': disk['sha256'],
                        'bytes': disk['bytes'], 'identity': disk['source_after']},
        'pinned_files': files, 'dependency_closure': ldd_records,
        'whole_guest_started': False, 'physical_execution': False,
        'scope': 'First original Ubuntu rootfs/systemd/standard-driver gate through Skrillex reference. '
                 'Host VirGL uses actual Mesa llvmpipe; no presenter, connected scanouts=0. '
                 'This cannot qualify visible KWin/KDE or physical GPU acceleration.',
        'completion_policy': 'Capture the first actual stop/fault or finite wall/instruction/call limit. '
             'If both systemd PID1 output and original serial root prompt appear, retain30s more '
             'then terminate only this owned process group. No guest commands are injected. '
             'Preserve original disk identity/hash and all serial/runner output. '
             'RNG host seed keeps sensitive register/operand dumps suppressed.'}
with (D / 'run-plan.json').open('x') as f:
    json.dump(plan, f, indent=2); f.write('\n')
print(json.dumps({'status': 'RUN_PLAN_READY_NOT_LAUNCHED', 'source_commit': plan['source_commit'],
                  'binary_sha256': plan['binary_sha256'], 'pinned_files': len(files),
                  'plan_sha256': digest(D / 'run-plan.json'), 'argv': command}))
