#!/usr/bin/env python3
"""Offline native06 pin/admission/closure/result controls; no CPU or hardware run."""
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / 'tools/p1/native06_pf_control.sh'
source = SCRIPT.read_text()
results = []


def function(name):
    single = re.search(r'^' + name + r'\(\) \{.*\}$', source, re.M)
    return (single or re.search(r'^' + name + r'\(\) \{\n.*?^\}', source, re.M | re.S)).group()


def pin(name):
    return shlex.split(re.search(r'^' + name + r'=(.*)$', source, re.M).group(1))[0]


def run(shell, env, expected):
    p = subprocess.run(['sh', '-c', shell], env=dict(os.environ, B='/usr/bin/env', **env),
                       capture_output=True, text=True, timeout=5)
    assert p.returncode == expected, (p.returncode, expected, p.stdout, p.stderr)
    return p


def passed(name):
    results.append(name)


subprocess.run(['sh', '-n', SCRIPT], check=True)
for args, expected in [(['plan'], 0), ([], 2), (['run', 'extra'], 2), (['offload'], 2)]:
    p = subprocess.run(['sh', SCRIPT, *args], capture_output=True, text=True, timeout=5)
    assert p.returncode == expected, (args, p.stderr)
    if expected == 0:
        assert 'host128MiB + control40MiB' in p.stdout and 'AS=32MiB stack=1MiB cpu=30s wall=60s grace=2s nice=19' in p.stdout
    passed('arguments-' + repr(args))

with tempfile.TemporaryDirectory(prefix='native06-pf-offline-') as tmp:
    root = Path(tmp)
    # This copy always retains unresolved pins even after the real launcher is sealed.
    unsealed = root / 'unsealed.sh'
    text = re.sub(r'^CPU_BYTES=.*$', 'CPU_BYTES=REQUIRED_NATIVE06_PF_BYTES', source, flags=re.M)
    text = re.sub(r'^CPU_SHA=.*$', 'CPU_SHA=REQUIRED_NATIVE06_PF_SHA256', text, flags=re.M)
    unsealed.write_text(text)
    p = subprocess.run(['sh', unsealed, 'run'], capture_output=True, text=True, timeout=5)
    assert p.returncode == 2 and not p.stdout
    assert p.stderr == 'NATIVE06_CONTROL_REFUSED unresolved_or_invalid_cpu_pins\n'
    passed('unsealed-run-refuses-before-host-or-record-access')

    validator = '\n'.join(function(n) for n in ('decimal', 'hex64', 'validate_cpu_pins'))
    digest = '0123456789abcdef' * 4
    for name, size, sha, expected in [
        ('minimum', '1', digest, 0), ('cap', '4194304', digest, 0),
        ('over-cap', '4194305', digest, 1), ('zero', '0', digest, 1),
        ('negative', '-1', digest, 1), ('long-integer', '99999999999999999999', digest, 1),
        ('size-placeholder', 'REQUIRED_NATIVE06_PF_BYTES', digest, 1),
        ('hash-placeholder', '1', 'REQUIRED_NATIVE06_PF_SHA256', 1),
        ('short-hash', '1', digest[:-1], 1), ('non-hex-hash', '1', digest[:-1] + 'g', 1),
    ]:
        run(validator + '\nvalidate_cpu_pins', {'CPU_BYTES': size, 'CPU_SHA': sha}, expected)
        passed('pins-' + name)

    memory = root / 'meminfo'
    threshold = (512 + 128 + 40) * 1024
    good = f'MemFree: {threshold} kB\nCmaFree: 524288 kB\nSwapTotal: 0 kB\n'
    for name, contents, expected in [
        ('exact-envelope', good, 0),
        ('one-kib-below', good.replace(str(threshold), str(threshold - 1)), 3),
        ('no-rss-credit', good.replace(str(threshold), str(threshold - 1)) + 'RssAnon: 999999999 kB\n', 3),
        ('swap', good.replace('SwapTotal: 0', 'SwapTotal: 1'), 2),
        ('duplicate', good + 'MemFree: 9999999 kB\n', 2),
        ('missing-cma', good.replace('CmaFree: 524288 kB\n', ''), 2),
    ]:
        memory.write_text(contents)
        p = run(function('control_capacity') + '\ncontrol_capacity "$MEM"', {'MEM': str(memory)}, expected)
        if expected in (0, 3):
            record = json.loads(p.stdout)
            assert record['active_guest_credit_bytes'] == 0
            assert record['remaining_bytes'] == (0 if expected == 0 else -1024)
        passed('capacity-' + name)

    # Test the real state parser with synthetic proc/files; ownership is stubbed.
    helpers = '\n'.join(function(n) for n in ('value', 'sha', 'starttime')) + '\n' + (
        'private_dir() { [ -d "$1" ] && [ ! -L "$1" ]; }\n'
        'regular() { [ -f "$1" ] && [ ! -L "$1" ]; }')
    state = function('closed_s33').replace('"/proc/$PID"', '"$PROC/$PID"')
    pins = {n: pin(n) for n in ('PID', 'START', 'BOOT', 'S33_RAW', 'S33_END')}
    for name in ('closed', 'wrong-raw', 'wrong-end', 'wrong-boot', 'wrong-pid', 'wrong-start',
                 'missing-end', 'linked-status', 'pid-present', 'binary-change'):
        case = root / name
        case.mkdir()
        sample = case / 'sample'
        sample.mkdir()
        proc = case / 'proc'
        proc.mkdir()
        binary = case / 'linux_direct16'
        binary.write_bytes(b'fixture-binary')
        values = {'host-boot-id': pins['BOOT'], 'runner-pid': pins['PID'],
                  'raw-status': pins['S33_RAW'], 'end.utc': pins['S33_END'],
                  'runner-start.stat': pins['PID'] + ' (fixture process) ' +
                  ' '.join(['S'] + ['0'] * 18 + [pins['START']] + ['0'] * 3)}
        for key, value in values.items():
            (sample / key).write_text(value + '\n')
        env = pins | {'S33': str(sample), 'S33_BINARY': str(binary), 'PROC': str(proc),
                      'S33_SHA': hashlib.sha256(binary.read_bytes()).hexdigest()}
        changes = {'wrong-raw': ('raw-status', '0'), 'wrong-end': ('end.utc', '2026-12-18T22:41:43Z'),
                   'wrong-boot': ('host-boot-id', 'wrong'), 'wrong-pid': ('runner-pid', '1'),
                   'wrong-start': ('runner-start.stat', values['runner-start.stat'].replace(pins['START'], '1'))}
        if name in changes:
            key, value = changes[name]
            (sample / key).write_text(value + '\n')
        elif name == 'missing-end':
            (sample / 'end.utc').unlink()
        elif name == 'linked-status':
            (sample / 'raw-status').unlink()
            (sample / 'raw-status').symlink_to(binary)
        elif name == 'pid-present':
            (proc / pins['PID']).mkdir()
        elif name == 'binary-change':
            binary.write_bytes(b'changed')
        p = run(helpers + '\n' + state + '\nclosed_s33', env, 0 if name == 'closed' else 1)
        if name == 'closed':
            assert p.stdout == f"closed status={pins['S33_RAW']} end={pins['S33_END']}\n"
        passed('predecessor-' + name)

    record = root / 'result'
    record.mkdir()
    ref, native = pin('REFERENCE_MARKER'), pin('NATIVE_MARKER')
    complete = ref + '\n' + native + '\n'
    for name, stdout, stderr, status, expected in [
        ('both', complete, '', '0', 0), ('reference-only', ref + '\n', '', '0', 1),
        ('native-only', native + '\n', '', '0', 1), ('duplicate-reference', complete + ref + '\n', '', '0', 1),
        ('duplicate-native', complete + native + '\n', '', '0', 1),
        ('substring', 'prefix ' + ref + '\n' + native + '\n', '', '0', 1),
        ('nonzero-status', complete, '', '124', 1), ('nonempty-stderr', complete, 'failure\n', '0', 1),
    ]:
        (record / 'stdout').write_text(stdout)
        (record / 'stderr').write_text(stderr)
        run(function('control_success') + '\ncontrol_success',
            {'record': str(record), 'status': status, 'REFERENCE_MARKER': ref, 'NATIVE_MARKER': native}, expected)
        passed('result-' + name)

print(json.dumps({'schema': 1, 'passed': len(results), 'cases': results,
                  'script_sha256': hashlib.sha256(SCRIPT.read_bytes()).hexdigest(),
                  'test_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                  'physical_execution': False, 'cpu_execution': False,
                  'scope': 'Plan, unresolved-pin refusal and extracted synthetic predicates only; real proc/mount/ownership, timeout and CPU execution are not qualified.'}, indent=2))
