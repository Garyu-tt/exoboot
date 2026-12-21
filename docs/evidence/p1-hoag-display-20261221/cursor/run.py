# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the isolated, synthetic cursor checks."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import resource
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cc', choices=['gcc', 'clang'], default='gcc')
    parser.add_argument('--mesa', action='store_true', help='also require sandboxed llvmpipe')
    parser.add_argument('--work', type=Path, default=Path(__file__).resolve().parents[2])
    args = parser.parse_args()
    base = Path(__file__).resolve().parent
    work = args.work.resolve()
    skr = work / 'skrillex'
    os.sched_setaffinity(0, {min(os.sched_getaffinity(0))})
    os.nice(19)
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    for line in (base / 'inputs.sha256').read_text().splitlines():
        digest, name = line.split('  ')
        if hashlib.sha256((work / name).read_bytes()).hexdigest() != digest:
            raise SystemExit('source changed: ' + name)
    text = (work / 'exoboot/tools/p1/native-virgl-presenter.c').read_text()
    view = work / 'exoboot/docs/evidence/p1-hoag-display-20261221/virtual'
    with tempfile.TemporaryDirectory(dir=base) as scratch:
        target = Path(scratch) / 'native-virgl-presenter.c'
        target.write_text(text)
        subprocess.run(['patch', '--batch', '--silent', '--fuzz=0', target.name],
                       cwd=scratch, input=(view / 'hoag-virtual.patch').read_bytes(),
                       env=dict(PATH='/usr/bin:/bin', TMPDIR=scratch), check=True, timeout=5)
        if hashlib.sha256(target.read_bytes()).hexdigest() != 'cd93b3c72289e71384d57f573ba1a045dd3d71a5d80859851edd53d88ebd33fc':
            raise SystemExit('unexpected virtual source')
        text = target.read_text()
    header = (view / 'hoag-virtual.h').read_text()
    start = header.index('static inline int p1_hoag_linear')
    linear = header[start:header.index('\n}', start)+2]
    fmt = text[text.index('static int source_format'):text.index('/* Called with the upstream renderer current')]
    expr = text.split('glUniform1f(s->opaque, ')[1].split(');')[0]
    for needle in ['cx,cy,64,64,0);', 'glBlendEquation(GL_FUNC_ADD);',
                   'glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);']:
        if text.count(needle) != 1:
            raise SystemExit('unexpected presenter path')
    # Only IDs 1 and 2 are fed to the test. The rest are unreachable switch labels.
    used = ['VIRGL_FORMAT_B8G8R8A8_UNORM', 'VIRGL_FORMAT_B8G8R8X8_UNORM']
    unused = sorted(set(re.findall(r'VIRGL_FORMAT_\w+', fmt)) - set(used))
    fmt = ('enum { ' + used[0] + '=1, ' + used[1] + '=2, ' +
           ', '.join(name + '=' + str(0x7000+i) for i, name in enumerate(unused)) + ' };\n' + fmt +
           'static int cursor_uniform(int flag) { const int opaque=0;\n'
           'struct x { int opaque; } slot={flag}, *image=&slot; return ' + expr + '; }\n')
    shaders = text[text.index('const char *vs ='):text.index('GLuint vertex = compile_shader')]
    with tempfile.TemporaryDirectory(dir=base) as tmp:
        d = Path(tmp)
        exe = d / 'probe'
        (d / 'format.inc').write_text(fmt)
        (d / 'shader.inc').write_text(shaders)
        (d / 'filter.inc').write_text(linear + '\n')
        env = dict(PATH='/usr/bin:/bin', TMPDIR=tmp, HOME=tmp, LC_ALL='C')
        cmd = [args.cc, '-std=c11', '-O0', '-Wall', '-Wextra', '-Werror', '-I', d,
               '-I', skr / 'docs/evidence/p1-virgl-finish-20261220/stubs',
               '-I', skr, '-I', skr / 'include', base / 'wire.c']
        cmd += [skr / 'source' / (name + '.c') for name in
                ('machine', 'virtio_split', 'virtio_block', 'virtio_mmio', 'virtio_gpu')]
        if args.mesa:
            cmd += ['-DMESA', base / 'mesa.c', '-l:libEGL.so.1', '-l:libGL.so.1']
        subprocess.run(cmd + ['-o', exe], cwd=d, env=env, check=True, timeout=30)
        run = [exe]
        if args.mesa:
            # Empty /dev, no /proc, /sys, display sockets or network. Never run outside.
            run = ['bwrap', '--die-with-parent', '--unshare-user', '--unshare-net', '--clearenv',
                   '--ro-bind', '/usr', '/usr', '--symlink', 'usr/lib', '/lib',
                   '--symlink', 'usr/lib64', '/lib64', '--ro-bind', '/etc/ld.so.cache', '/etc/ld.so.cache',
                   '--dir', '/dev', '--tmpfs', '/tmp', '--ro-bind', exe, '/probe',
                   '--setenv', 'LIBGL_ALWAYS_SOFTWARE', 'true', '--setenv', 'GALLIUM_DRIVER', 'llvmpipe',
                   '--setenv', 'LP_NUM_THREADS', '0', '--setenv', 'MESA_SHADER_CACHE_DISABLE', 'true',
                   '--setenv', 'EGL_PLATFORM', 'surfaceless', '--setenv', 'MESA_LOADER_DRIVER_OVERRIDE', 'swrast',
                   '--setenv', '__EGL_VENDOR_LIBRARY_FILENAMES', '/usr/share/glvnd/egl_vendor.d/50_mesa.json',
                   '--setenv', 'HOME', '/tmp', '--setenv', 'XDG_RUNTIME_DIR', '/tmp', '--chdir', '/tmp', '--', '/probe']
        subprocess.run(run, check=True, cwd=d, env=env, timeout=20)


if __name__ == '__main__':
    main()
