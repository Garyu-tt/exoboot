#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline probe. Read specific public source blobs and compile only the device test."""
import hashlib
import io
import json
import os
from pathlib import Path
import resource
import subprocess
import sys
import tarfile
import tempfile

HERE = Path(__file__).resolve().parent
SKR = 'c84b347c01184a3dbbba8d80ca5927938fd53df8'
G08 = '19768100914f53e569cf37faef57a68dd1af2186'
EXO = 'd55e77ea49607690278cf5ed10bc3d7a241ccfd0'
BUILDER = 'b594cfb14e521227debcc96c226199a3a5ab37c4'
UNITS = 'virtio_gpu virtio_mmio virtio_block virtio_split machine'.split()
SOURCES = ['source/' + name + '.c' for name in UNITS]
ADAPTER = 'tools/virgl/virtio_gpu_virgl.c'
FILES = (SOURCES + ['include/skrillex/' + name + '.h' for name in UNITS] +
         [ADAPTER, 'tools/linux/replay_gpu.c', 'tests/virtio_gpu_fixture.h',
          'tests/virtio_gpu_regression.c'])
MESON = 'tools/p1/build_host_virgl_probe.py'
LINK = 'tools/p1/build_integrated_native_runtime_v2.py'
CLOSE = 'docs/evidence/p1-g08-native16-physical-20261220/g08-closure.json'
EXPECTED = {
    'legacy': {'capsets': 2, 'id4_reads': 0, 'denied': 10, 'legacy_submits': 1},
    'sentinel': {'capsets': 3, 'id4_reads': 1, 'denied': 9, 'legacy_submits': 1},
    'id4_only_init': False, 'id4_zero_max_init': False,
    'rejected_feature_masks': [8, 16, 24], 'host_visible_shm': False,
    'context_init_4': 0x1205, 'blob_opcodes': 0x1200, 'indexed_fence': 0x1205,
}
BUILDS = [
    ('gcc', ['-O2'], []),
    ('clang', ['-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all'], []),
    ('aarch64-linux-gnu-gcc', ['-O2', '-static', '-mcpu=cortex-a57', '-mno-outline-atomics'],
     ['qemu-aarch64', '-cpu', 'cortex-a57']),
]


def digest(data):
    return hashlib.sha256(data).hexdigest()


def require(ok, description):
    if not ok:
        raise ValueError(description)


def run(w, *args):
    env = dict(PATH='/usr/bin:/bin', LC_ALL='C', TMPDIR=str(w), GIT_NO_LAZY_FETCH='1',
               GIT_ALLOW_PROTOCOL='file', GIT_OPTIONAL_LOCKS='0', GIT_CONFIG_NOSYSTEM='1',
               GIT_CONFIG_GLOBAL='/dev/null')
    p = subprocess.run(args, cwd=w, env=env, stdout=subprocess.PIPE,
                       stderr=subprocess.PIPE, timeout=45)
    if p.returncode or p.stderr:
        sys.stderr.buffer.write(p.stderr)
        raise RuntimeError(f'{args[0]} returned {p.returncode} or unexpected stderr')
    return p.stdout


def archive(w, repo, revision, names):
    raw = run(w, 'git', '-C', repo, 'archive', '--format=tar', revision, '--', *names)
    with tarfile.open(fileobj=io.BytesIO(raw), mode='r:') as src:
        require(src.pax_headers.get('comment') == revision, 'unexpected archive revision')
        require(sorted(m.name for m in src if m.isfile()) == sorted(names), 'source list mismatch')
        return {name: src.extractfile(name).read() for name in names}


def verify(w, skr, exo):
    files = archive(w, skr, SKR, FILES)
    require(files == archive(w, skr, G08, FILES), 'G08 device, fixture or adapter mismatch')
    for literal in (b'.num_capsets = 2', b'cap->id = index + 1;', b'if (index >= 2)',
                    b'virgl_renderer_context_create('):
        require(literal in files[ADAPTER], 'legacy adapter source changed')
    for name in FILES:
        path = w / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(files[name])
    public = archive(w, exo, EXO, [MESON, LINK, CLOSE])
    prev = archive(w, exo, BUILDER, [MESON, LINK])
    require(public[MESON] == prev[MESON] and b'-Dvenus=false' in public[MESON]
            and b'-Ddrm-renderers=[]' in public[MESON], 'host build flags changed')
    for tree in (prev, public):
        require(b"V/'runtime/lib/libvirglrenderer.so.1'" in tree[LINK], 'link input changed')
    closure = json.loads(public[CLOSE])
    require(digest(public[CLOSE]) == 'eebd5b6c9db4eeba084c35efc8082ebbe54bc20a27f7de98e08b42230aadb9bb'
            and closure['xorg_ready_verified'] and closure['authenticated_client_verified']
            and not any(closure[k] for k in ('guest_3d_verified', 'panel_verified', 'kde_verified'))
            and closure['runner']['resource_frames'] == 1564, 'public G08 scope changed')
    probe = (HERE / 'probe.c').read_bytes()
    (w / 'probe.c').write_bytes(probe)
    report = {'skrillex': SKR, 'same_selected_files_as': G08, 'exoboot': EXO,
              'previous_builder': BUILDER, 'g08_closure_sha256': digest(public[CLOSE]),
              'probe_sha256': digest(probe), 'builds': [], 'execution': 'synthetic-only'}
    common = ['-std=c11', '-Wall', '-Wextra', '-Wpedantic', '-Werror', '-UNDEBUG',
              '-Iinclude', '-Itests', 'probe.c', *SOURCES, '-o', 'probe']
    reference = None
    for cc, flags, emulator in BUILDS:
        run(w, cc, *flags, *common)
        out = run(w, *emulator, './probe')
        actual = json.loads(out)
        require(actual == EXPECTED, f'{cc} returned unexpected results')
        require(reference is None or out == reference, 'builds disagree')
        reference = out
        report['builds'].append({'cc': cc, 'options': flags, 'emulator': emulator,
                                 'output_sha256': digest(out)})
    report['measurements'] = json.loads(reference)
    return report


if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit('usage: run.py SKRILLEX_REPOSITORY EXOBOOT_REPOSITORY')
    os.sched_setaffinity(0, {min(os.sched_getaffinity(0))})
    os.nice(19 - os.nice(0))
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    with tempfile.TemporaryDirectory(dir=HERE) as tmp:
        result = verify(Path(tmp), *[Path(x).resolve(strict=True) for x in sys.argv[1:]])
        print(json.dumps(result, indent=2, sort_keys=True))
