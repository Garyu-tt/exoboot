#!/usr/bin/env python3
"""Bounded host controls of the sealed launcher's actual shell functions.

No mount, Switch, serial, network, guest, or GPU operation. A derived fixture
rewrites only fixed RAM paths and two snapshot inputs into this scratch folder;
the BusyBox applet interface delegates to installed GNU/POSIX host utilities.
Consequently this is not a claim of target BusyBox/runtime qualification.
"""
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import time

HERE = Path(__file__).resolve().parent
SOURCE = Path('/workspace/scratch/36b210e80f6e/exoboot/tools/p1/launch_stock_compressed_s31.sh')
GATE_SOURCE = SOURCE.with_name('native-memory-admission.awk')
EXPECTED = 'a384454b7d1da2406e05117ebdeb02a113f14e12bdaa13c1036c5317df121420'
digest = lambda b: hashlib.sha256(b).hexdigest()
source = SOURCE.read_bytes()
assert digest(source) == EXPECTED
work = HERE / 'fixture'
work.mkdir(exist_ok=False)
ram = work / 'ram'
d = ram / 'p1-proshka-s31-01'
d.mkdir(parents=True)
old = ram / 'sample-30'
old.mkdir()
boot = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'
(old / 'host-boot-id').write_text(boot + '\n')
(old / 'raw-status').write_text('143\n')
gate = d / 'admission.awk'
gate_bytes = GATE_SOURCE.read_bytes()
assert digest(gate_bytes) == 'c297e59ab24a1f58d439f27837ccaf947a7b6828dd6d698185d22d4d2dd1a449'
gate.write_bytes(gate_bytes)
meminfo = work / 'source.meminfo'
mounts = work / 'source.mounts'
meminfo.write_text('MemFree: 4000000 kB\nCmaFree: 500000 kB\nSwapTotal: 0 kB\n')
mounts.write_text('scratch-test-input-only\n')
trigger = work / 'change-gate-after-entry'
shim = work / 'busybox-shim'
q = shlex.quote
shim.write_text('#!/bin/sh\nset -u\n'
    'if [ "$1" = cat ] && [ "${2:-}" = ' + q(str(mounts)) + ' ] && [ -f ' + q(str(trigger)) + ' ]; then\n'
    '  printf "# controlled change after entry seal\\n" >> ' + q(str(gate)) + '\n'
    '  rm -- ' + q(str(trigger)) + '\nfi\nexec "$@"\n')
shim.chmod(0o700)
prefix = source.decode().split('\n[ "$#" -eq 1 ] || die arguments\n')[0]
prefix = prefix.replace('B=/p0/busybox', 'B=' + q(str(shim)))
prefix = prefix.replace('/run/p0', str(ram))
prefix = prefix.replace('/proc/meminfo', str(meminfo)).replace('/proc/mounts', str(mounts))
(work / 'fixture-functions.sh').write_text(prefix)
records = []


def command(name, argv, expected=0, input_bytes=None):
    start = time.monotonic()
    result = subprocess.run(argv, input=input_bytes, stdin=subprocess.DEVNULL if input_bytes is None else None,
                            capture_output=True, timeout=20)
    (HERE / (name + '.stdout')).write_bytes(result.stdout)
    (HERE / (name + '.stderr')).write_bytes(result.stderr)
    record = dict(name=name, argv=argv, exit_code=result.returncode, expected=expected,
                  elapsed_seconds=time.monotonic() - start,
                  stdout_sha256=digest(result.stdout), stderr_sha256=digest(result.stderr))
    records.append(record)
    assert result.returncode == expected, (record, result.stdout, result.stderr)
    return result


def shell(name, body, expected=0, detached=False, input_bytes=None):
    script = work / (name + '.sh')
    script.write_text(prefix + '\n' + body + '\n')
    argv = ['sh', str(script)]
    if detached:
        argv.insert(0, 'setsid')
    return command(name, argv, expected, input_bytes)


command('syntax', ['sh', '-n', str(SOURCE)])
plan = command('plan', ['sh', str(SOURCE), 'plan']).stdout.decode().splitlines()
assert len(plan) == 27 and plan[7:10] == ['1536', '8000000000', 'native']
assert '--max-calls=1100000' in plan and '--disk-cow-limit-mib=256' in plan
assert '--code-fingerprint' in plan and '--rng-seed-host' in plan
assert '--gpu-virgl=gl' in plan and '--gpu-output=720x1280:90' in plan
assert 'systemd.unit=graphical.target' in plan[-1] and 'rdinit=' not in plan[-1] and ' init=' not in plan[-1]
assert '/s30/vmlinuz-' in plan[5]
assert '--serial-stdin' in plan and '--net-user' in plan

shell('quiescent-pass', 'quiescent')
(old / 'raw-status').unlink()
shell('missing-old-status-refused', 'quiescent', 1)
(old / 'raw-status').write_text('143\n')
(old / 'runner-pid').write_text(str(os.getpid()) + '\n')
shell('live-recorded-pid-refused', 'quiescent', 1)
(old / 'runner-pid').unlink()
program = work / 'linux_direct16'
shutil.copyfile(shutil.which('sleep'), program)
program.chmod(0o700)
owned = subprocess.Popen([str(program), '15'], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
try:
    shell('unrecorded-real-runtime-name-refused', 'quiescent', 1)
finally:
    owned.terminate()
    owned.wait(timeout=5)
shell('quiescent-after-owned-exit-pass', 'quiescent')

out = work / 'capacity-pass'
out.mkdir()
shell('capacity-valid-gate-pass', 'capacity prestage ' + q(str(out)))
report = json.loads((out / 'memory.json').read_bytes())
assert report['host_reserve_bytes'] == 168 * 1048576
assert report['base_already_resident_bytes'] == 0
assert report['cow_full_cap_including_metadata_bytes'] == 256 * 1048576
assert report['cma_free_preserved_bytes'] == 500000 * 1024
assert report['cached_or_mem_available_credit_bytes'] == 0
out = work / 'capacity-insufficient'
out.mkdir()
meminfo.write_text('MemFree: 1000000 kB\nCmaFree: 500000 kB\nSwapTotal: 0 kB\n')
shell('capacity-insufficient-refused', 'capacity prestage ' + q(str(out)), 3)
meminfo.write_text('MemFree: 4000000 kB\nCmaFree: 500000 kB\nSwapTotal: 0 kB\n')
out = work / 'capacity-first-seal'
out.mkdir()
gate.write_bytes(gate_bytes + b'# controlled change before entry seal\n')
shell('gate-changed-before-capacity-refused', 'capacity prestage ' + q(str(out)), 2)
assert not (out / 'meminfo').exists() and not (out / 'memory.json').exists()
gate.write_bytes(gate_bytes)
out = work / 'capacity-second-seal'
out.mkdir()
trigger.write_text('armed\n')
shell('gate-changed-after-entry-refused', 'capacity prestage ' + q(str(out)), 2)
assert (out / 'meminfo').exists() and not (out / 'memory.json').exists()
assert not trigger.exists() and gate.read_bytes() != gate_bytes
gate.write_bytes(gate_bytes)

begin = '    "$B" sed \'s/.*) //\' "/proc/$$/stat" > "$S/supervisor.stat-tail"'
end = '    printf \'%s\\n\' "$$" > "$S/supervisor-pid"'
check = prefix[prefix.index(begin):prefix.index(end)] if begin in prefix else source.decode()[source.decode().index(begin):source.decode().index(end)]
# The check is textually copied from the original supervisor branch. It only
# reads the actual process session/TTY/stdin and writes its own scratch stat.
session_dir = work / 'sessions'
session_dir.mkdir()
body = 'S=' + q(str(session_dir)) + '\n' + check + '\nprintf "owned detached session accepted\\n"'
shell('attached-session-refused', body, 2)
shell('detached-null-stdin-pass', body, 0, detached=True)
shell('detached-pipe-stdin-refused', body, 2, detached=True, input_bytes=b'')

result = dict(schema='p1-s31-launcher-host-controls-v1', source=str(SOURCE), source_sha256=EXPECTED,
              fixture_functions_sha256=digest(prefix.encode()), gate_sha256=digest(gate_bytes),
              scope='Host POSIX/GNU controls; real /proc session and process probes; no target BusyBox, mount, GPU, guest, USB or network actions',
              physical_execution=False, cases=len(records), passed=len(records), records=records)
(HERE / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(dict(cases=len(records), passed=len(records), source_sha256=EXPECTED)))
