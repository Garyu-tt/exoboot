#!/usr/bin/env python3
"""Reproduce the reviewed Connect Windows build using existing isolated tools.
Runs on mirbi-linux only. Does not execute Windows programs or access devices.
"""
from pathlib import Path
import argparse
import datetime
import hashlib
import json
import platform
import re
import subprocess
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--base', type=Path, required=True)
parser.add_argument('--deps', type=Path, required=True)
parser.add_argument('--gate-sha256', required=True)
parser.add_argument('--attempt', default='attempt01')
parser.add_argument('--source-subdir', default='source')
args = parser.parse_args()
assert platform.node() == 'mirbi-linux', 'Use the authorized build server'
assert re.fullmatch(r'attempt[0-9]{2}', args.attempt)
assert re.fullmatch(r'source(?:-attempt[0-9]{2})?', args.source_subdir)
assert re.fullmatch(r'[0-9a-f]{64}', args.gate_sha256)
base, deps = args.base.resolve(), args.deps.resolve()
source = base / args.source_subdir
gatepath = source / 'tools/exoboot/connect/review/R20_CONNECT.json'
digest = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
assert digest(gatepath) == args.gate_sha256, 'Gate identity mismatch'
gate = json.loads(gatepath.read_text())
assert gate['status'] == 'PASS_SOURCE_REVIEW'
assert len(gate['files']) == gate['file_count'] == 22
for name, expected in gate['files'].items():
    path = source / name
    assert path.resolve().is_relative_to(source) and not path.is_symlink()
    assert path.stat().st_size == expected['bytes'] and digest(path) == expected['sha256'], name
assert digest(source / gate['freeze']['path']) == gate['freeze']['sha256']
for review in gate['reviews']:
    assert digest(source / review['path']) == review['sha256'], review['path']

logs = base / 'logs'
logs.mkdir(exist_ok=True)
build = base / 'build' / args.attempt
build.mkdir(parents=True, exist_ok=False)
cmake = deps / 'cmake-3.31.12-linux-x86_64/bin/cmake'
ninja = deps / 'ninja/ninja'
toolbin = deps / 'llvm-mingw-20261117-ucrt-ubuntu-22.04-x86_64/bin'
compiler = toolbin / 'x86_64-w64-mingw32-clang++'
record = {'status': 'RUNNING', 'server': platform.node(), 'platform': platform.platform(),
          'started_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
          'gate_sha256': args.gate_sha256, 'file_set_digest': gate['file_set_digest'],
          'runner_sha256': digest(Path(__file__)), 'source': str(source), 'build': str(build),
          'commands': [], 'artifacts': [], 'windows_executed': False, 'device_operations': False}
resultpath = logs / (args.attempt + '-result.json')

def save():
    resultpath.write_text(json.dumps(record, indent=2) + '\n')

def run(label, command):
    command = [str(item) for item in command]
    logfile = logs / (args.attempt + '-' + label + '.log')
    with logfile.open('xb') as output:
        result = subprocess.run(command, cwd=base, stdout=output, stderr=subprocess.STDOUT)
    record['commands'].append({'stage': label, 'argv': command, 'exit_code': result.returncode,
                               'log': str(logfile), 'log_sha256': digest(logfile)})
    save()
    if result.returncode:
        raise RuntimeError(label + ' failed; inspect ' + str(logfile))

try:
    save()
    run('cmake-version', [cmake, '--version'])
    run('compiler-version', [compiler, '--version'])
    run('ninja-version', [ninja, '--version'])
    run('configure', [cmake, '-S', source / 'tools/exoboot/connect', '-B', build, '-G', 'Ninja',
        '-DCMAKE_MAKE_PROGRAM=' + str(ninja),
        '-DCMAKE_TOOLCHAIN_FILE=' + str(source / 'tools/exoboot/connect/cmake/mingw-x64.cmake'),
        '-DEXO_CONNECT_TOOLCHAIN_BIN=' + str(toolbin), '-DEXO_CONNECT_SOURCE_REVIEWED=ON',
        '-DEXO_CONNECT_BUILD_TESTS=ON', '-DCMAKE_BUILD_TYPE=Release'])
    run('build', [cmake, '--build', build, '--parallel', '2'])
    for name in ('ExobootConnect.exe', 'ExobootConnectTests.exe'):
        path = build / name
        data = path.read_bytes()
        assert data[:2] == b'MZ'
        pe = int.from_bytes(data[60:64], 'little')
        assert data[pe:pe+4] == b'PE\0\0' and int.from_bytes(data[pe+4:pe+6], 'little') == 0x8664
        assert int.from_bytes(data[pe+24:pe+26], 'little') == 0x20b
        record['artifacts'].append({'path': str(path), 'bytes': len(data),
                                    'sha256': digest(path), 'format': 'PE32+ x86_64'})
    record['status'] = 'PASS_BUILD_ONLY'
except Exception as error:
    record['status'] = 'FAILED'
    record['error'] = str(error)
finally:
    record['finished_utc'] = datetime.datetime.now(datetime.timezone.utc).isoformat()
    save()
print(json.dumps(record, indent=2))
sys.exit(0 if record['status'] == 'PASS_BUILD_ONLY' else 1)
