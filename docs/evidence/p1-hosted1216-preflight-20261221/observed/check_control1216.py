#!/usr/bin/env python3
"""Verify completed, offline installed1216 CPU outputs against the published 1280 control."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import stat


def digest(data):
    return sha256(data).hexdigest()


def need(condition, reason):
    if not condition:
        raise ValueError(reason)


# Exoboot p1-stock-native18-candidate-20261221/observed/report.json
# sha256 ca78d066e0e8cd732dcb817983e09a177f2486f944a482da7c7a235b3e84f220
NORMAL1280 = '9fd2e0d6596b853bc5f94afd928e257dabfe034ec1b66aba9424886d21ebc14e'
FILES = {
    'initrd.expanded': (38792704, 'fa8616079b7f71ac7bbe011c8a169395a29a215497d177f749bb4de404a05874'),
    'new-stock.cow': (134164480, '4135eac2e9507f8182d97c1de485bbb38e4a081755f21d794e58de2e6a47b8f7'),
    'guest.log': (0, digest(b'')),
    'status.txt': (2, digest(b'3\n')),
}
LAYOUT1216 = (b'hosted-layout=installed1216 installer-capable=0 ram-mib=1216 mapped=1275068416 '
              b'e820-ram=1274675200 kernel=15128968 initrd=38792704 initrd-at=49f01000')
LAYOUT1280 = (b'hosted-layout=installed1280 installer-capable=0 ram-mib=1280 mapped=1342177280 '
              b'e820-ram=1341784064 kernel=15128968 initrd=38792704 initrd-at=4df01000')
TIME = re.compile(rb' elapsed-ns=([1-9][0-9]{0,19}) ')
MAX_RUNNER = 32767


def normalized(data):
    """Return the timing-normalized *1216* bytes only after a full historical comparison."""
    need(0 < len(data) <= MAX_RUNNER and data.endswith(b'\n'), 'runner size or termination')
    lines = data.split(b'\n')
    need([row for row in lines if row.startswith(b'hosted-layout=')] == [LAYOUT1216],
         'expected the exact installed1216 layout once')
    samples = [i for i, row in enumerate(lines) if row.startswith(b'runtime-stats ')]
    need(len(samples) == data.count(b' elapsed-ns=') == 5, 'runtime count')
    previous = 0
    for n, index in enumerate(samples):
        row = lines[index]
        final = int(n == 4)
        ticks = min(n + 1, 4)
        progress = f'retired={ticks*65536} calls={ticks*8}'.encode()
        prefix = f'runtime-stats final={final} mode=native'.encode()
        time = TIME.match(row, len(prefix))
        need(row.startswith(prefix) and time and previous < int(time[1]) < 1 << 64,
             'elapsed timestamps must be positive, increasing uint64 values')
        previous = int(time[1])
        need(row[time.end():].startswith(b'clock-valid=1 '+progress+b' rip=') and
             row.endswith(b' accounting-fault=0'), 'runtime progress or accounting')
        if not final:
            need(index > 0 and lines[index-1].startswith(b'progress '+progress+b' rip='), 'progress record')
        fixed = f'fixed-cache-stats version=2 final={final} '.encode()+progress+b' '
        need(lines[index+1].startswith(fixed), 'missing paired fixed-cache v2 record')
    need(any(row.startswith(b'stop=guest instruction budget exhausted rip=') and
             b' retired=262144 ' in row and b' calls=32 ' in row for row in lines[samples[-1]+2:]),
         'expected instruction budget stop')
    need(b'virtio-blk read=0 written=0 guest-flushes=0' in lines, 'unexpected block activity')
    # This projection is injective over accepted records modulo the five allowed
    # time fields. Never replace a partial row or accept an old layout directly.
    actual = TIME.sub(b' elapsed-ns=0 ', data)
    historical = actual.split(b'\n')
    historical[lines.index(LAYOUT1216)] = LAYOUT1280
    need(digest(b'\n'.join(historical)) == NORMAL1280, 'full Native18 control projection mismatch')
    return actual


def check_file(path):
    """Check a completed regular file without following its final symlink."""
    before = path.lstat()
    need(stat.S_ISREG(before.st_mode), 'expected a regular file')
    runner = path.name == 'runner.log'
    if runner:
        need(0 < before.st_size <= MAX_RUNNER, 'runner size')
    else:
        size, expected = FILES[path.name]
        need(before.st_size == size, 'artifact size')
    with path.open('rb') as stream:
        need(os.path.samestat(before, os.fstat(stream.fileno())), 'file replaced before read')
        if runner:
            data = stream.read(MAX_RUNNER+1)
            need(len(data) == before.st_size, 'runner length changed')
        else:
            seal = sha256()
            remaining = size
            while remaining:
                block = stream.read(min(remaining, 1 << 20))
                need(block, 'short read')
                seal.update(block)
                remaining -= len(block)
            need(seal.hexdigest() == expected, 'artifact digest')
        need(not stream.read(1), 'trailing data')
        after = os.fstat(stream.fileno())
    need(os.path.samestat(before, path.lstat()) and before.st_mtime_ns == after.st_mtime_ns and
         before.st_size == after.st_size, 'file changed during check')
    if runner:
        return data


def control(directory):
    directory = Path(directory)
    need(stat.S_ISDIR(directory.lstat().st_mode), 'control directory')
    data = check_file(directory/'runner.log')
    clean = normalized(data)
    for name in FILES:
        check_file(directory/name)
    return dict(runner_sha256=digest(data), normalized_1216_sha256=digest(clean))


def review(left, right=None):
    reports = [control(left)]
    if right is not None:
        reports.append(control(right))
        for name in ('runner.log', 'new-stock.cow'):
            need(not (Path(left)/name).samefile(Path(right)/name), 'same runner or COW')
        need(reports[0]['runner_sha256'] != reports[1]['runner_sha256'], 'reused timing record')
        need(reports[0]['normalized_1216_sha256'] == reports[1]['normalized_1216_sha256'],
             'different normalized controls')
    return dict(schema='installed1216-cpu-output-v1', outputs=reports, projected_1280_sha256=NORMAL1280,
                initrd_sha256=FILES['initrd.expanded'][1], cow_sha256=FILES['new-stock.cow'][1],
                layout_mib=1216, retired=262144, calls=32, disk_read=0, disk_written=0,
                accounting_fault=0, physical_execution=False, guest_3d=False, target_authorized=False,
                package_verified=False, launch_provenance_verified=False)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('left', type=Path)
    parser.add_argument('right', type=Path, nargs='?')
    args = parser.parse_args()
    try:
        print(json.dumps(review(args.left, args.right), indent=2, sort_keys=True))
    except OSError:
        parser.error('cannot read completed control files')
    except ValueError as exc:
        parser.error(str(exc))
