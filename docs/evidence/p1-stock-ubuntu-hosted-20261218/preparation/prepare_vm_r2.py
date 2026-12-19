#!/usr/bin/env python3
"""Continue the preserved preparation after correcting only a synthetic fixture."""
from pathlib import Path
import fcntl
import hashlib
import json
import os
import shutil
import stat
import subprocess
import time
import traceback

P = Path('/srv/mirbi/memory/projects/p1-a6a743')
D = P / 'stock-desktop-hosted-01'
BASE = P / 'ubuntu-desktop-session-disk-01'
EXPECTED = {
    'ubuntu-desktop.ext4': ('32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202', 3221225472),
    'vmlinuz-6.8.0-151-generic': ('fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be', 15128968),
    'initrd.img-6.8.0-151-generic': ('6877e6f862d7812c061b192add26ac849f6bd8ed00d15eececda9ba590d35863', 19657493),
}

def digest(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as f:
        for b in iter(lambda: f.read(4 * 1024 * 1024), b''):
            h.update(b)
    return h.hexdigest()

def identity(s):
    return {n: getattr(s, n) for n in ('st_dev', 'st_ino', 'st_mode', 'st_nlink',
                                      'st_size', 'st_mtime_ns', 'st_ctime_ns')}

prior = json.loads((D / 'prepare-result.json').read_text())
assert prior['status'] == 'PREPARATION_FAILED'
assert prior['failed_stage'] == 'tiny combined translated control'
assert prior['commands'][1]['name'] == 'host-gpu-adapter' and prior['commands'][1]['exit_code'] == 0
assert digest(D / 'host-gpu-adapter.stdout') == prior['commands'][1]['stdout_sha256']
assert digest(D / 'host-gpu-adapter.stderr') == prior['commands'][1]['stderr_sha256']
assert not (D / 'prepare-r2-result.json').exists()
record = {k: prior[k] for k in ('source_commit', 'source_tree', 'runtime_package',
          'runtime_files', 'runtime_environment', 'selected_dependencies')}
record.update(schema='p1-stock-desktop-hosted-preparation-r2', whole_guest_started=False,
              physical_operations=False, host_mounts=[], guest_changes=[], commands=[],
              prior_receipt_sha256=digest(D / 'prepare-result.json'),
              prior_host_gpu_control_reused=True, recipe_sha256=digest(__file__),
              fixture_correction='Original synthetic fixture accessed physical0xf0000008 through '
                'profile16 early mappings, which cover the RAM extents, not that MMIO window; it correctly faulted at '
                'RIP0x100020a after2 instructions. Use the established32MiB synthetic layout '
                'for direct MMIO reads. Original kernel entry remains a separate profile16 control. '
                'Runtime and original distribution inputs unchanged.',
              start_utc=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()))
env = dict(os.environ)
for key in ('LD_PRELOAD', 'LD_AUDIT', 'DISPLAY', 'WAYLAND_DISPLAY'):
    env.pop(key, None)
env.update(record['runtime_environment'])
binary = D / 'runtime/bin/ld16-reference-net-gpu-zstd'
assert digest(binary) == record['runtime_files']['bin/ld16-reference-net-gpu-zstd']['sha256']
t0 = time.monotonic()
stage = 'corrected synthetic control'

def run(name, args, expected, bound=45):
    started = time.monotonic()
    with (D / (name + '.stdout')).open('xb') as out, (D / (name + '.stderr')).open('xb') as err:
        r = subprocess.run([str(x) for x in args], env=env, stdout=out, stderr=err, timeout=bound)
    item = {'name': name, 'argv': [str(x) for x in args], 'exit_code': r.returncode,
            'elapsed_seconds': time.monotonic() - started,
            'stdout_sha256': digest(D / (name + '.stdout')),
            'stderr_sha256': digest(D / (name + '.stderr'))}
    record['commands'].append(item)
    assert r.returncode == expected, item
    return (D / (name + '.stdout')).read_bytes(), (D / (name + '.stderr')).read_bytes()

def copy_original(source, name):
    expected_hash, expected_size = EXPECTED[name]
    fd = os.open(source, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
    try:
        fcntl.flock(fd, fcntl.LOCK_SH | fcntl.LOCK_NB)
        before = identity(os.fstat(fd))
        assert stat.S_ISREG(before['st_mode']) and before['st_size'] == expected_size
        assert identity(os.stat(source, follow_symlinks=False)) == before
        with os.fdopen(os.dup(fd), 'rb') as f:
            h = hashlib.sha256()
            for block in iter(lambda: f.read(4 * 1024 * 1024), b''):
                h.update(block)
        assert h.hexdigest() == expected_hash
        os.lseek(fd, 0, os.SEEK_SET)
        target = D / 'inputs' / (name + '.partial')
        assert not target.exists()
        cmd = ['/usr/bin/cp', '--reflink=auto', '--sparse=always', '--',
               '/proc/self/fd/' + str(fd), str(target)]
        started = time.monotonic()
        result = subprocess.run(cmd, pass_fds=(fd,), capture_output=True, timeout=240)
        (D / ('copy-' + name + '.stdout')).write_bytes(result.stdout)
        (D / ('copy-' + name + '.stderr')).write_bytes(result.stderr)
        assert result.returncode == 0, result.stderr
        assert target.stat().st_size == expected_size and digest(target) == expected_hash
        with target.open('rb') as f:
            os.fsync(f.fileno())
        after = identity(os.fstat(fd))
        assert before == after == identity(os.stat(source, follow_symlinks=False))
        assert (target.stat().st_dev, target.stat().st_ino) != (before['st_dev'], before['st_ino'])
        final = D / 'inputs' / name
        assert not final.exists()
        target.rename(final)
        return {'source': str(source), 'destination': str(final), 'bytes': expected_size,
                'sha256': expected_hash, 'source_before': before, 'source_after': after,
                'destination_identity': identity(final.stat()), 'source_unchanged': True,
                'argv': cmd, 'elapsed_seconds': time.monotonic() - started}
    finally:
        os.close(fd)

try:
    tiny = D / 'tiny-control'
    out, err = run('combined-mmio-rng-control-r2', [binary, tiny / 'kernel', tiny / 'initrd',
        '32', '1000', 'reference', '--rng-seed-host', '--net-user',
        '--gpu-virgl=gl', '--gpu-software-test', '--disk-ro=' + str(tiny / 'disk.raw')], 3)
    assert out == b'\x02\x01\x10\x09\x20'
    assert b'bytes=32 source=getrandom guest-consumption=unverified' in err
    assert b'gpu-virgl close-ok=1' in err
    assert all(word not in err for word in (b'guest-gpr', b'guest-xmm', b'guest-read', b'guest-bytes=', b' rcx='))
    assert (tiny / 'disk.raw').read_bytes() == bytes(4096)
    stage = 'fresh stock input copy'
    assert shutil.disk_usage(D).free >= 5 * 1024**3
    (D / 'inputs').mkdir(mode=0o700)
    record['inputs'] = {}
    for name in EXPECTED:
        source = BASE / name if name.endswith('.ext4') else BASE / 'rootfs/boot' / name
        record['inputs'][name] = copy_original(source, name)
    stage = 'original loader composition: one instruction only'
    cmdline = ('console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 '
        'root=UUID=8f40a6a7-43c6-40df-8fe1-000000000002 ro rootwait '
        'systemd.unit=graphical.target nolapic noapic acpi=off hpet=disable')
    out, err = run('original-kernel-one-instruction', [binary,
        D / 'inputs/vmlinuz-6.8.0-151-generic', D / 'inputs/initrd.img-6.8.0-151-generic',
        '1536', '1', 'reference', '--profile16', '--native-kernel-zstd', '--rng-seed-host',
        '--rtc-host', '--net-user', '--gpu-virgl=gl', '--gpu-software-test', '--max-calls=1',
        '--progress=1', '--disk-ro=' + str(D / 'inputs/ubuntu-desktop.ext4'), '--cmdline=' + cmdline], 3)
    assert b'loads=4' in err and b'elf-sha256=f883f62f6ac4bc06f4e295f74f16fccf10eece84c249aee772b4297a70ddf390' in err
    assert b'rng-seed-host setup-type=9 bytes=32 source=getrandom' in err
    assert b'software-test=1 software-renderer=1' in err and b'connected-scanouts=0' in err
    assert b'retired=1' in err and b'calls=1' in err
    assert b'gpu-virgl close-ok=1' in err
    record['original_entry_control_scope'] = 'One original kernel instruction; no stock OS boot or userspace acceptance'
    record['cmdline'] = cmdline
    record['status'] = 'READY_FOR_REVIEW_WHOLE_GUEST_NOT_STARTED'
except BaseException as error:
    record.update(status='PREPARATION_FAILED', failed_stage=stage,
                  exception_type=type(error).__name__, exception=str(error))
    (D / 'prepare-r2-traceback.txt').write_text(traceback.format_exc())
    raise
finally:
    record.update(elapsed_seconds=time.monotonic() - t0,
                  end_utc=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()))
    with (D / 'prepare-r2-result.json').open('x') as f:
        json.dump(record, f, indent=2); f.write('\n')
    print(json.dumps({'status': record.get('status'), 'failed_stage': record.get('failed_stage'),
                      'elapsed_seconds': record['elapsed_seconds'], 'directory': str(D)}))
