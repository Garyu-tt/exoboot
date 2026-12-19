#!/usr/bin/env python3
"""Build only. No full guest, physical command or system installation."""
from pathlib import Path
import hashlib
import json
import os
import subprocess
import time

ROOT = Path('/workspace/scratch/a6a743c60dfe')
SOURCE = ROOT / 'skrillex-stock-desktop-hosted-p1'
OUT = ROOT / 'stock-desktop-hosted-preparation'
COMMIT = '082cee6e39620f35600506287057b1b79be8e5d4'

def git(*args):
    return subprocess.check_output(['git', '-C', str(SOURCE), *args]).decode().strip()

def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()

assert git('rev-parse', 'HEAD') == COMMIT
assert not git('status', '--porcelain')
assert not (OUT / 'build-result.json').exists()
command = [
    'make', '-j2', '-f', 'Makefile', '-f', str(OUT / 'hosted.mk'),
    'build/ld16-reference-net-gpu-zstd', 'build/replay-gpu',
    'CC=/usr/bin/cc', 'CFLAGS=-O2',
    'VIRGL_CPPFLAGS=' + ' '.join('-I' + str(ROOT / p) for p in (
        'virgl-probe/native-deps/usr/include',
        'egl-probe-validation/include',
        'virgl-probe/virglrenderer-ca50e008863837e094747a69974dde3ae148aeaa-ca50e008863837e094747a69974dde3ae148aeaa/src',
        'virgl-probe/build-native/src')),
    'VIRGL_LDLIBS=' + str(ROOT / 'virgl-probe/build-native/src/libvirglrenderer.so.1') + ' -l:libepoxy.so.0',
    'SLIRP_CFLAGS=-I' + str(ROOT / 'skrillex-net-user-p1/build/net-user-deps/include/slirp'),
    'SLIRP_LIBS=' + str(ROOT / 'skrillex-net-user-p1/build/net-user-deps/lib/libslirp.so.0'),
    'ZSTD_CFLAGS=-I/usr/include', 'ZSTD_LIBS=-l:libzstd.so.1',
]
environment = dict(os.environ)
for name in ('LD_PRELOAD', 'LD_AUDIT'):
    environment.pop(name, None)
record = {'source_commit': COMMIT, 'source_tree': git('rev-parse', 'HEAD^{tree}'),
          'argv': command, 'cwd': str(SOURCE), 'physical_operations': False,
          'whole_guest_started': False, 'source_changes': [],
          'start_utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
          'compiler_version': subprocess.check_output(['/usr/bin/cc', '--version']).decode(),
          'compiler_sha256': sha(Path('/usr/bin/cc').resolve()),
          'recipe_sha256': sha(__file__), 'make_fragment_sha256': sha(OUT / 'hosted.mk')}
t = time.monotonic()
with (OUT / 'build.stdout').open('xb') as stdout, (OUT / 'build.stderr').open('xb') as stderr:
    result = subprocess.run(command, cwd=SOURCE, env=environment, stdout=stdout,
                            stderr=stderr, timeout=240)
record.update(exit_code=result.returncode, elapsed_seconds=time.monotonic() - t)
record['outputs'] = {n: {'bytes': (SOURCE / 'build' / n).stat().st_size,
                         'sha256': sha(SOURCE / 'build' / n)}
                     for n in ('ld16-reference-net-gpu-zstd', 'replay-gpu')
                     if (SOURCE / 'build' / n).exists()}
record['logs'] = {n: {'bytes': (OUT / n).stat().st_size, 'sha256': sha(OUT / n)}
                  for n in ('build.stdout', 'build.stderr')}
record['source_clean_after'] = not git('status', '--porcelain')
(OUT / 'build-result.json').write_text(json.dumps(record, indent=2) + '\n')
print(json.dumps(record))
assert result.returncode == 0
assert record['source_clean_after']
