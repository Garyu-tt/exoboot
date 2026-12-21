#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a private presenter copy. Run CPU tests only. No devices or images."""
from hashlib import sha256
from pathlib import Path
import importlib.util
import os
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
BASE = HERE.parent
NEW = 'cd93b3c72289e71384d57f573ba1a045dd3d71a5d80859851edd53d88ebd33fc'


def read(path, pin):
    data = path.read_bytes()
    if path.is_symlink() or sha256(data).hexdigest() != pin:
        raise ValueError(f'unexpected input {path.name}')
    return data.decode('ascii')


def prepare(directory):
    read(BASE/'check.py', 'b92bd7942e8621e23647c4a46863847c3284543cf47718bad683b86420522ac8')
    read(BASE/'nvgldemo.h', '67bf3f2a18194d72d0e654529bc8fd8d065ca3270a6812a29232b0a222f75d35')
    spec = importlib.util.spec_from_file_location('reference', BASE/'check.py')
    ref = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(ref)
    ref.emit(directory)
    source = directory/'native-virgl-presenter.c'
    source.write_text(read(ref.P1/source.name,
        '97fc14cbf53c85d4408ff8f53bb396b62a2c1e7aa9422c1ef2083c6794a51bef'), encoding='ascii')
    read(HERE/'hoag-virtual.h', '7990ad22bb0edc349fb1ab38034b087ed172a49e3967cfe027c15ad6d590e485')
    patch = read(HERE/'hoag-virtual.patch',
                 '4f8248e2495e613a0b8d60d032b929400a0302ca6077906817705246885e66fd')
    subprocess.run(['patch', '--silent', '--batch', '--fuzz=0', '-p0'], input=patch.encode(),
                   cwd=directory, check=True)
    src = read(source, NEW)
    # Use the same scalar GL stubs as the G09 fixture. Extract the patched
    # drawing code verbatim. No shader, framebuffer or EGL entry point runs.
    base = (directory/'reviewed.inc').read_text(encoding='ascii')
    pre = base[:base.index('static int valid_rect(')]
    pre = pre.replace('int opaque; ImportedImage', 'int opaque, flip_y; ImportedImage')
    mix = base[base.index('static double mix_at('):base.index('/* Returns the RGB byte offset')]
    draw = src[src.index('static int valid_rect('):src.index('static SkrVirtioGpuResult present(')]
    body = src[src.index('    if (s->scanout.texture) {', src.index('static SkrVirtioGpuResult present(')):
               src.index('    glDisableVertexAttribArray(0);')]
    mode = src[src.index('    out->sink.displays[0] = '):src.index('    fprintf(s->log, "native-presenter view=')]
    if (pre.count('int opaque, flip_y;') != 1 or 'p1_hoag_quad(' not in draw or
            'p1_hoag_clip(' not in body or 'P1_VIEW_W' not in mode or
            'unsigned w = P1_LCD_W, h = P1_LCD_H, rotation = 0;' not in src):
        raise ValueError('unexpected presenter layout')
    for name, text in [('cpu', pre+mix), ('resource', draw), ('draw', body), ('mode', mode)]:
        (directory/(name+'.inc')).write_text(text, encoding='ascii')
    return ref


def main():
    variants = [
        ('gcc', [], []),
        ('clang', [], []),
        ('gcc', ['-fsanitize=undefined', '-fno-sanitize-recover=all'], []),
        ('aarch64-linux-gnu-gcc', ['-static'], ['qemu-aarch64', '-cpu', 'cortex-a57'])
    ]
    with tempfile.TemporaryDirectory() as name:
        d = Path(name).resolve()
        ref = prepare(d)
        print('presenter_sha256=' + NEW, flush=True)
        for cc, flags, emulator in variants:
            exe = d / 'test'
            command = [cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-pedantic',
                       '-I', d, '-I', HERE, '-I', BASE, '-I', ref.P1, '-I', ref.SKR/'tools/virgl',
                       '-I', ref.SKR/'include', *flags, HERE/'check_view.c',
                       ref.P1/'native-presenter-geometry.c', ref.P1/'native-output-device.c',
                       '-lm', '-o', exe]
            print(' '.join([cc, *flags, *emulator]), flush=True)
            subprocess.run(command, cwd=d, check=True, env=dict(os.environ, TMPDIR=str(d)))
            for arg in ['bad-size', 'wide', 'wide-y']:
                subprocess.run([*emulator, exe, arg], cwd=d, check=True)


if __name__ == '__main__':
    main()
