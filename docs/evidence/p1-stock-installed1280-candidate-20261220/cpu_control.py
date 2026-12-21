#!/usr/bin/env python3
"""Run the bounded QEMU user-mode CPU control. No serial or graphics options."""
import argparse
import os
from pathlib import Path
import subprocess

from candidate import (LOADER, SYSTEM, build_check, control, initrd, interval,
                       need, seal)


def main(build, egl, virgl, kernel, packed, base, out):
    os.umask(0o077)
    build_check(build)
    seal(kernel, *interval.STOCK['kernel'])
    seal(base, *interval.STOCK['base'])
    ld = egl/'ld-linux-aarch64.so.1'
    seal(ld, *LOADER)
    data = initrd(packed)
    rt = build/'runtime'
    out.mkdir(mode=0o700)
    rd, cow = out/'initrd.expanded', out/'new-stock.cow'
    with rd.open('xb') as f:
        f.write(data)
    seal(rd, *interval.STOCK['initrd'])
    need(not cow.exists() and not cow.is_symlink(), 'existing overlay')
    argv = ['/usr/bin/qemu-aarch64', '-cpu', 'cortex-a57', ld, '--inhibit-cache', '--library-path',
            f'{rt}/lib:{virgl}:{egl}', rt/'bin/linux_direct16', kernel, rd, '1280', '262144', 'native',
            '--graphics-boot-budget', '--max-calls=4096', '--progress=65536', '--installed1280',
            '--native-kernel-zstd', '--runtime-stats', '--code-fingerprint', '--disk-zstd='+str(base),
            '--disk-cow='+str(cow), '--disk-cow-limit-mib=128', '--cmdline='+SYSTEM]
    with (out/'runner.log').open('xb') as err, (out/'guest.log').open('xb') as stdout:
        run = subprocess.run(argv, stdin=subprocess.DEVNULL, stdout=stdout, stderr=err, cwd=out,
                             env={'LC_ALL': 'C'}, timeout=200)
    with (out/'status.txt').open('xb') as f:
        f.write(f'{run.returncode}\n'.encode('ascii'))
    seal(base, *interval.STOCK['base'])
    control(out)
    print('QEMU CPU control passed, 262144 instructions, 32 calls, no physical result')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('build', 'egl', 'virgl', 'kernel', 'packed', 'base', 'out'):
        parser.add_argument(name, type=Path)
    try:
        main(**{k: p.absolute() for k, p in vars(parser.parse_args()).items()})
    except (OSError, ValueError, subprocess.SubprocessError):
        parser.error('offline CPU control failed')
