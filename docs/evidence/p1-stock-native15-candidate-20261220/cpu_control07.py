#!/usr/bin/env python3
"""Opt-in local QEMU CPU control. Never run as part of package verification."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tarfile

import candidate07 as check
from pins07 import BINARY, need, seal

QEMU = Path('/usr/bin/qemu-aarch64')


def command(c, build, egl, virgl, kernel, base, out):
    rt = build/'runtime'
    need(all(':' not in str(d) for d in (rt, virgl, egl)), 'ambiguous library path')
    return [str(QEMU), '-cpu', 'cortex-a57', str(egl/'ld-linux-aarch64.so.1'),
            '--inhibit-cache', '--library-path', f'{rt}/lib:{virgl}:{egl}', str(build/BINARY),
            str(kernel), str(out/'initrd.expanded'), '1280', '262144', 'native',
            '--graphics-boot-budget', '--max-calls=4096', '--progress=65536', '--installed1280',
            '--native-kernel-zstd', '--runtime-stats', '--code-fingerprint', '--disk-zstd='+str(base),
            '--disk-cow='+str(out/'new-stock.cow'), '--disk-cow-limit-mib=128', '--cmdline='+c.SYSTEM]


def run(args):
    os.umask(0o077)
    pins, c = check.verify(args)
    build, egl, virgl, kernel, base, out = (getattr(args, k).absolute() for k in
                                            ('build', 'egl', 'virgl', 'kernel', 'base', 'out'))
    need(not out.exists() and not out.is_symlink() and
         all(not out.resolve().is_relative_to(d.resolve()) for d in
             (build, args.reference, egl, virgl)), 'fresh private control directory')
    seal(QEMU, check.QEMU)
    c.seal(kernel, *c.interval.STOCK['kernel'])
    c.seal(base, *c.interval.STOCK['base'])
    c.seal(egl/'ld-linux-aarch64.so.1', *c.LOADER)
    data = c.initrd(args.packed)
    argv = command(c, build, egl, virgl, kernel, base, out)
    out.mkdir(mode=0o700)
    with (out/'initrd.expanded').open('xb') as f:
        f.write(data)
    c.seal(out/'initrd.expanded', *c.interval.STOCK['initrd'])
    cow = out/'new-stock.cow'
    need(not cow.exists() and not cow.is_symlink(), 'existing overlay')
    seal(build/BINARY, pins['binary_sha256'])
    with (out/'runner.log').open('xb') as err, (out/'guest.log').open('xb') as stdout:
        result = subprocess.run(argv, stdin=subprocess.DEVNULL, stdout=stdout, stderr=err, cwd=out,
                                env={'LC_ALL': 'C'}, timeout=200)
    with (out/'status.txt').open('xb') as f:
        f.write(f'{result.returncode}\n'.encode('ascii'))
    seal(build/BINARY, pins['binary_sha256'])
    c.seal(base, *c.interval.STOCK['base'])
    c.control(out)
    with (out/'cpu07.json').open('x') as f:
        print(json.dumps(check.receipt(out, pins, args.pins_sha256), indent=2), file=f)
    print('Native15 CPU control passed, 262144 instructions, 32 calls, no physical result')


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    check.common(cli)
    for name in ('egl', 'virgl', 'kernel', 'packed', 'base', 'out'):
        cli.add_argument(name, type=Path)
    try:
        run(cli.parse_args())
    except (OSError, ValueError, TypeError, KeyError, IndexError, AttributeError,
            subprocess.SubprocessError, tarfile.TarError):
        cli.error('Native15 CPU control failed')
