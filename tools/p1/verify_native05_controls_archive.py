#!/usr/bin/env python3
"""Verify a sealed physical native05 CPU-control export without device access."""
import argparse
import gzip
import hashlib
import json
import os
import re
import tarfile
from pathlib import Path, PurePosixPath

SHA = 'b971e720ba833b4e002d6fd0b096515d737dbbafd18c1951e7374e42796c89e3'
SIZE = 1018847
META = 'p1-native05-export-01/source.sha256'
ROOTS = ('p1-native05-cpu-control-01', 'p1-native05-cpu-control-02')
CPU_SHA = 'ea5758523a8c942fd31b82abb18785b2baa715347fc1cfb1ceee85f81b16a9bc'
SCRIPT_SHA = '8540291f12d31c78977ebd62f09f8466e5e04ee940c35feb5e744e773b94a81c'
MARKER = 'Legacy RCP/RSQRT: hardware=0 API=59160 guest=23664 faults=72 PASS'


def need(value, message):
    if not value:
        raise ValueError(message)


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as src:
        for block in iter(lambda: src.read(65536), b''):
            h.update(block)
    return h.hexdigest()


def identity(path):
    s = path.stat()
    return [s.st_dev, s.st_ino, s.st_size, s.st_mtime_ns, s.st_ctime_ns]


def safe_name(name):
    p = PurePosixPath(name)
    need(str(p) == name and not p.is_absolute() and '..' not in p.parts,
         'noncanonical archive path')
    need(re.fullmatch(r'[A-Za-z0-9_./-]+', name) and
         (name == META or p.parts[0] in ROOTS), 'unexpected member')
    return name


def verify(archive, output):
    need(archive.resolve() == archive.absolute() and not archive.is_symlink(), 'archive link')
    before = identity(archive)
    need(before[2] == SIZE and digest(archive) == SHA, 'sealed archive mismatch')
    with archive.open('rb') as src:
        os.fsync(src.fileno())
    inflated = 0
    with gzip.open(archive, 'rb') as src:
        for block in iter(lambda: src.read(65536), b''):
            inflated += len(block)
            need(inflated <= 8 * 1024 * 1024, 'gzip expansion bound')
    need(output.parent.resolve() == output.parent.absolute(), 'destination parent link')
    output.mkdir(mode=0o700, exist_ok=False)
    names, files, total = set(), {}, 0
    with tarfile.open(archive, 'r:gz') as src:
        for member in src:
            name = safe_name(member.name.rstrip('/') if member.isdir() else member.name)
            need(name not in names, 'duplicate member')
            names.add(name)
            need(len(names) <= 128 and not member.pax_headers and not member.sparse,
                 'extended archive or member-count bound')
            need(member.type in (tarfile.REGTYPE, tarfile.AREGTYPE, tarfile.DIRTYPE),
                 'nonordinary member')
            target = output / name
            if member.isdir():
                need(member.size == 0, 'directory payload')
                target.mkdir(mode=0o700, parents=True, exist_ok=True)
                continue
            total += member.size
            need(0 <= member.size and total <= 8 * 1024 * 1024, 'payload bound')
            target.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
            h, count = hashlib.sha256(), 0
            with src.extractfile(member) as inp, target.open('xb') as out:
                for block in iter(lambda: inp.read(65536), b''):
                    out.write(block)
                    h.update(block)
                    count += len(block)
                out.flush()
                os.fsync(out.fileno())
            need(count == member.size and digest(target) == h.hexdigest(), 'member readback')
            files[name] = dict(bytes=count, sha256=h.hexdigest())
    read = lambda name: (output / name).read_text(encoding='ascii')
    expected = {}
    for line in read(META).splitlines():
        match = re.fullmatch(r'([0-9a-f]{64})  (.+)', line)
        need(match, 'source hash syntax')
        sha, name = match.groups()
        safe_name(name)
        need(name not in expected, 'duplicate source hash')
        expected[name] = sha
    need(expected.keys() == files.keys() - {META}, 'source inventory mismatch')
    need(all(files[name]['sha256'] == sha for name, sha in expected.items()), 'source hash mismatch')
    for root in ROOTS:
        need(files[root + '/x64-sse-approx'] == dict(bytes=1130608, sha256=CPU_SHA), 'CPU seal')
    need(files[ROOTS[1] + '/control.sh'] == dict(bytes=16973, sha256=SCRIPT_SHA), 'control seal')
    one = ROOTS[0] + '/run-attempt-21557/'
    two = ROOTS[1] + '/run-attempt-22975/'
    need(read(one + 'raw-status').strip() == '127' and read(one + 'stdout') == '' and
         read(one + 'stderr').strip() == 'nice: applet not found', 'first attempt outcome')
    need(read(two + 'raw-status').strip() == '0' and read(two + 'stderr') == '' and
         read(two + 'stdout').splitlines().count(MARKER) == 1, 'physical CPU outcome')
    for prefix in (one, two):
        for stage in ('before', 'after'):
            need(read(prefix + 's33.' + stage).strip() ==
                 'closed status=3 end=2026-12-18T22:41:42Z', 'S33 state changed')
    need(read(two + 'priority-policy').strip() ==
         'requested_nice=19 verified_owner_nice=19 method=self-renice-before-fork', 'priority policy')
    stat = lambda name: read(two + name).rsplit(') ', 1)[1].split()
    old, new = stat('priority-owner.before.stat'), stat('priority-owner.after.stat')
    child = stat('control-start.stat')
    need(old[19] == new[19] and new[16] == '19' and child[16] == '19', 'priority identity/nice')
    need(identity(archive) == before and digest(archive) == SHA, 'archive changed')
    result = dict(schema='exoboot-native05-controls-archive-verification-v1', verified=True,
                  archive=str(archive), archive_bytes=SIZE, archive_sha256=SHA,
                  extracted_directory=str(output), regular_member_count=len(files),
                  member_total_bytes=total, uncompressed_tar_bytes=inflated,
                  all_source_hashes_verified=True, all_files_fsync_and_readback_verified=True,
                  directory_power_loss_durability_claimed=False,
                  first_attempt_cpu_executed=False, second_attempt_physical_cpu_pass=True,
                  physical_cpu_marker=MARKER, guest_boot_qualified=False, kde_qualified=False,
                  files=files)
    with (output / 'verification.json').open('x') as out:
        json.dump(result, out, indent=2)
        out.write('\n')
        out.flush()
        os.fsync(out.fileno())
    print(json.dumps({k: v for k, v in result.items() if k != 'files'}, indent=2))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--archive', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    os.umask(0o077)
    verify(args.archive, args.output)
