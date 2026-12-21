#!/usr/bin/env python3
"""Offline review of a particular RAM desktop candidate and two QEMU CPU controls."""
import argparse
import gzip
import hashlib
import importlib.util
import json
from pathlib import Path
import re


def need(v, name):
    if not v:
        raise ValueError(name)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def file_sha(p):
    need(p.is_file() and not p.is_symlink(), 'regular file')
    with p.open('rb') as f:
        h = hashlib.sha256()
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def seal(p, size, expected):
    need(p.stat().st_size == size and file_sha(p) == expected, 'input digest')


def library():
    p = Path(__file__).resolve().parents[1] / 'p1-guest-3d-interval-20261220/check_submits.py'
    need(file_sha(p) == '7664bc65bda28a8fc617671c4d5099a693244365d1c130f81cf3f3f72525304e',
         'interval source')
    spec = importlib.util.spec_from_file_location('stock_interval', p)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


interval = library()
BINARY = 'e1a3e35e0fb2b5022ed3e56c048a6592ae02cec7a3a933ec1f2bd1e20ad513d3'
COW = '4135eac2e9507f8182d97c1de485bbb38e4a081755f21d794e58de2e6a47b8f7'
NORMAL = '9fd2e0d6596b853bc5f94afd928e257dabfe034ec1b66aba9424886d21ebc14e'
PACKED = (19657493, '6877e6f862d7812c061b192add26ac849f6bd8ed00d15eececda9ba590d35863')
LOADER = (200688, 'de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b')
SKR = '5cb0883777e67d136f34a49ddf9641c0df5a9669'
EXO = '88fe317ce0ca18b24fd23c41d4ed6b6f826d2ad3'
SYSTEM = 'console=tty0 ' + interval.COMMAND + ' fbcon=nodefer modules_load=virtio_gpu,virtio_input'
HOST = '/run/p0'
FUTURE = HOST + '/p1-stock-amd64v1-s36-01'
EGL = HOST + '/p1-a6a743/egl'
LIBS = HOST + '/p1-stock-amd64v1-s35-01/runtime/lib:' + HOST + '/p1-a6a743/virgl/lib:' + EGL + '/lib'
INPUTS = dict(kernel=HOST+'/p1-a6a743/s30/vmlinuz-6.8.0-151-generic',
              initrd=HOST+'/p1-stock-amd64v1-s32-01/initrd.img',
              base=HOST+'/p1-proshka-s31-01/base/ubuntu-desktop.skrz')


def profile():
    """Proposed target argv only. No shell, mounts, device access or execution."""
    return [EGL+'/lib/ld-linux-aarch64.so.1', '--inhibit-cache', '--library-path', LIBS,
            FUTURE+'/linux_direct16', INPUTS['kernel'], INPUTS['initrd'], '1280', '12000000000',
            'native', '--graphics-boot-budget', '--max-calls=1650000', '--progress=8000000',
            '--installed1280', '--serial-stdin', '--rtc-host', '--native-kernel-zstd',
            '--rng-seed-host', '--runtime-stats', '--code-fingerprint', '--disk-zstd='+INPUTS['base'],
            '--disk-cow='+FUTURE+'/cow/tmpfs/root.cow', '--disk-cow-limit-mib=128',
            '--gpu-virgl=gl', '--gpu-output=720x1280:90', '--input-evdev', '/dev/input/event3',
            '--input-evdev', '/dev/input/event6', '--cmdline='+SYSTEM]


def target(data):
    config = interval.arguments(data)
    need(config == (8000000, 12000000000, 1650000, 128, False,
                    ['/dev/input/event3', '/dev/input/event6'], 'graphics-boot-budget', INPUTS),
         'stock CLI contract')
    need(data == b''.join(a.encode('ascii')+b'\0' for a in profile()), 'target argv')
    return dict(bytes=len(data), sha256=sha(data), argc_with_loader=len(profile()),
                issued=False, network=False, wall_seconds_proposed=24000)


def build_check(build):
    rt = build/'runtime'
    seal(rt/'bin/linux_direct16', 668536, BINARY)
    seal(rt/'MANIFEST.json', 398108, '6a7e0ee84ef12b4583b1c7f0a0371267e1e929ef3f8a735550d3c7ba7df03809')
    seal(rt/'SHA256SUMS', 2323, 'ea2da204201cd0f9bddd18b7c46fc03963b32c2f54e09b24aa696625d01bae34')
    seal(build/'commands.json', 287311, 'fe6c48eb615d594c42160aac6cdc579461532a32ea904ce878ef7d6bae4208de')
    seal(build/'integrated-runtime-arm64-addon.tar.gz', 7830935,
         'e9f7eacc03e42e9dee8d35a97f211b3be02e7d4d17aafb86a6ebfbf3c0b33b3f')
    for line in (rt/'SHA256SUMS').read_text().splitlines():
        h, name = line.split('  ')
        need(h == file_sha(rt/name), 'file list')
    m = json.loads((rt/'MANIFEST.json').read_bytes())
    d = m['fixed_cache_diagnostics']
    g = d['gpu_submits']
    need(m['skrillex_commit'] == SKR and m['exoboot_source']['commit'] == EXO and
         m['cpu_profile'] == 'experimental-amd64-v1' and m['native_cache']['profile'] == 'dense-two-way'
         and d['enabled'] and d['audit']['pass'] and d['runtime_binary_sha256'] == BINARY and
         g['enabled'] and g['macro'] == '-DSKR_DIAGNOSTIC_GPU_SUBMITS=1' and
         'optional-gpu-submit-stats-v1' in m['features_compiled'], 'build flags')
    commands = json.loads((build/'commands.json').read_bytes())
    for cmd in commands:
        for stream in ('stdout', 'stderr'):
            need(file_sha(build/(cmd['name']+'.'+stream)) == cmd[stream+'_sha256'], 'stream')
    return dict(binary_sha256=BINARY, skrillex=SKR, exoboot_source=EXO, commands=len(commands),
                streams=2*len(commands), nonzero=sum(c['exit_code'] != 0 for c in commands))


def initrd(packed):
    seal(packed, *PACKED)
    src = packed.read_bytes()
    split = 11561984
    data = src[:split]+gzip.decompress(src[split:])
    need((len(data), sha(data)) == interval.STOCK['initrd'], 'original expanded archive')
    return data


def normalized(data):
    # All bytes except five positive timing observations must match the pinned control.
    need(0 < len(data) < 32768 and data.endswith(b'\n'), 'runner size')
    elapsed = [int(x) for x in re.findall(rb' elapsed-ns=([1-9][0-9]{0,19}) ', data)]
    need(len(elapsed) == 5 and elapsed == sorted(set(elapsed)), 'time')
    result = re.sub(rb' elapsed-ns=[1-9][0-9]{0,19} ', b' elapsed-ns=0 ', data)
    need(sha(result) == NORMAL, 'runner content')
    return result


def control(d):
    seal(d/'initrd.expanded', *interval.STOCK['initrd'])
    seal(d/'new-stock.cow', 134164480, COW)
    seal(d/'guest.log', 0, sha(b''))
    seal(d/'status.txt', 2, sha(b'3\n'))
    p = d/'runner.log'
    need(p.is_file() and not p.is_symlink() and p.stat().st_size < 32768, 'runner')
    return normalized(p.read_bytes())


def review(build, kernel, packed, base, left, right):
    package = build_check(build)
    seal(kernel, *interval.STOCK['kernel'])
    seal(base, *interval.STOCK['base'])
    initrd(packed)
    for fname in ('runner.log', 'new-stock.cow'):
        need(not (left/fname).samefile(right/fname), 'same input')
    need(control(left) == control(right), 'controls differ')
    plan = target(b''.join(a.encode('ascii')+b'\0' for a in profile()))
    return dict(package=package, proposed_target=plan, original_inputs=interval.STOCK,
                cpu_controls=2, normalized_log_sha256=NORMAL, fresh_cow_sha256=COW,
                retired=262144, calls=32, disk_read=0, disk_written=0, accounting_fault=0,
                guest_3d=False, physical_execution=False, target_authorized=False)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('build', 'kernel', 'packed', 'base', 'left', 'right'):
        parser.add_argument(name, type=Path)
    try:
        print(json.dumps(review(**vars(parser.parse_args())), indent=2))
    except (OSError, ValueError, TypeError, KeyError, IndexError):
        parser.error('candidate verification failed')
