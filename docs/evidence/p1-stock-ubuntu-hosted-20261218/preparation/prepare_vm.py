#!/usr/bin/env python3
"""Stage a fresh stock-disk copy and qualify the host closure. No OS boot."""
from pathlib import Path
import base64
import fcntl
import hashlib
import io
import json
import os
import shutil
import stat
import struct
import subprocess
import sys
import tarfile
import time
import traceback

P = Path('/srv/mirbi/memory/projects/p1-a6a743')
D = P / 'stock-desktop-hosted-01'
BASE = P / 'ubuntu-desktop-session-disk-01'
EGL = Path('/srv/mirbi/memory/projects/exoboot-visual-20261217-3eb8805d/exodus-build/host-deps')
ELIB = EGL / 'usr/lib/x86_64-linux-gnu'
SLIRP = Path('/home/mirbi/projects/noosphere-novm-r02/runtime/usr/lib/x86_64-linux-gnu')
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

def write_json(name, data):
    with (D / name).open('x') as f:
        json.dump(data, f, indent=2)
        f.write('\n')

record = {'schema': 'p1-stock-desktop-hosted-preparation-v1',
          'source_commit': '082cee6e39620f35600506287057b1b79be8e5d4',
          'source_tree': '364f953f1d0b2be7875b9ca1e2e1fd062a3ffb3c',
          'whole_guest_started': False, 'physical_operations': False,
          'host_mounts': [], 'system_installations': [], 'guest_changes': [],
          'start_utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
          'recipe_sha256': digest(__file__), 'commands': []}
assert not (D / 'prepare-result.json').exists()
t0 = time.monotonic()
stage = 'unpack'

def run(name, args, expected, env, bound=30, stdin=None):
    start = time.monotonic()
    with (D / (name + '.stdout')).open('xb') as out, (D / (name + '.stderr')).open('xb') as err:
        r = subprocess.run([str(x) for x in args], stdin=stdin, env=env,
                           stdout=out, stderr=err, timeout=bound)
    item = {'name': name, 'argv': [str(x) for x in args], 'exit_code': r.returncode,
            'elapsed_seconds': time.monotonic() - start,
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
    package = json.loads((D / 'runtime-package-receipt.json').read_text())
    encoded = ''
    for chunk in package['chunks']:
        p = D / 'upload' / chunk['name']
        assert p.stat().st_size == chunk['chars'] and digest(p) == chunk['sha256']
        encoded += p.read_text('ascii')
    payload = base64.b64decode(encoded, validate=True)
    assert len(payload) == package['bytes'] and hashlib.sha256(payload).hexdigest() == package['sha256']
    with (D / 'hosted-runtime.tgz').open('xb') as f:
        f.write(payload)
    runtime = D / 'runtime'
    runtime.mkdir(mode=0o700)
    with tarfile.open(fileobj=io.BytesIO(payload), mode='r:gz') as archive:
        total = 0
        for member in archive.getmembers():
            path = Path(member.name)
            assert member.isfile() and not path.is_absolute() and '..' not in path.parts
            assert member.size <= 2 * 1024 * 1024
            total += member.size
            assert total <= 4 * 1024 * 1024
            target = runtime / path
            target.parent.mkdir(parents=True, exist_ok=True)
            with target.open('xb') as f:
                f.write(archive.extractfile(member).read())
            target.chmod(0o755 if path.parts[0] == 'bin' else 0o644)
    manifest = json.loads((runtime / 'manifest.json').read_text())
    assert manifest['source_commit'] == record['source_commit']
    assert manifest['source_tree'] == record['source_tree']
    for name, entry in manifest['files'].items():
        p = runtime / name
        assert p.stat().st_size == entry['bytes'] and digest(p) == entry['sha256']
    record['runtime_package'] = package
    record['runtime_files'] = manifest['files']
    stage = 'private dependency inspection'
    assert digest(SLIRP / 'libslirp.so.0') == '12ee83fb069a5be30b9e450f69a5e07eec4861f2e9b574c46a4052f086c341f3'
    assert digest(ELIB / 'libzstd.so.1') == '2b6086dc619ad12d716a5a6a6cec162b7ff9a71bd772b1d07b51751c503afefd'
    environment = dict(os.environ)
    for key in ('LD_PRELOAD', 'LD_AUDIT', 'DISPLAY', 'WAYLAND_DISPLAY'):
        environment.pop(key, None)
    selected_env = {
        'LD_LIBRARY_PATH': ':'.join(map(str, (runtime / 'lib', SLIRP, ELIB))),
        '__EGL_VENDOR_LIBRARY_FILENAMES': str(EGL / 'usr/share/glvnd/egl_vendor.d/50_mesa.json'),
        'LIBGL_DRIVERS_PATH': str(ELIB / 'dri'),
        'LIBGL_ALWAYS_SOFTWARE': '1', 'GALLIUM_DRIVER': 'llvmpipe',
        'MESA_SHADER_CACHE_DISABLE': 'true', 'LP_NUM_THREADS': '1',
    }
    environment.update(selected_env)
    record['runtime_environment'] = selected_env
    binary = runtime / 'bin/ld16-reference-net-gpu-zstd'
    loader, _ = run('runtime-ldd', ['/usr/bin/ldd', binary], 0, environment)
    assert b'not found' not in loader
    dependencies = [ELIB / 'libEGL.so.1', ELIB / 'libEGL_mesa.so.0',
                    ELIB / 'libgallium-25.0.7-2+deb13u1.so',
                    ELIB / 'dri/swrast_dri.so', ELIB / 'libLLVM.so.19.1',
                    SLIRP / 'libslirp.so.0', ELIB / 'libzstd.so.1',
                    EGL / 'usr/share/glvnd/egl_vendor.d/50_mesa.json']
    record['selected_dependencies'] = {str(p): {'resolved': str(p.resolve()),
        'bytes': p.stat().st_size, 'sha256': digest(p)} for p in dependencies}
    stage = 'actual host adapter control'
    out, err = run('host-gpu-adapter', [runtime / 'bin/replay-gpu', '--software-test'],
                   0, environment, 45)
    assert b'texture transfer and live-resource cleanup: PASS' in out
    assert b'software-test=1 software-renderer=1' in err and b'connected-scanouts=0' in err
    stage = 'tiny combined translated control'
    sys.path.insert(0, str(runtime / 'evidence'))
    from linux_replay_cli import image
    data = image()
    struct.pack_into('<I', data, 0x268, 0x100)
    struct.pack_into('<4sIII', data, 2816, b'LToP', 16, 16, 0x80000009)
    code = bytes.fromhex('ba f8 03 00 00')
    for address in (0xf0000000, 0xf0002000, 0xf0003000):
        code += b'\xbf' + struct.pack('<I', address) + bytes.fromhex('8b 47 08 ee')
    code += bytes.fromhex('48 8b be 50 02 00 00 8b 47 08 ee 8b 47 0c ee f4')
    data[3072:3072 + len(code)] = code
    tiny = D / 'tiny-control'
    tiny.mkdir()
    (tiny / 'kernel').write_bytes(data)
    (tiny / 'initrd').write_bytes(b'I')
    (tiny / 'disk.raw').write_bytes(bytes(4096))
    out, err = run('combined-mmio-rng-control', [binary, tiny / 'kernel', tiny / 'initrd',
        '1536', '1000', 'reference', '--profile16', '--rng-seed-host', '--net-user',
        '--gpu-virgl=gl', '--gpu-software-test', '--disk-ro=' + str(tiny / 'disk.raw')],
        3, environment, 45)
    assert out == b'\x02\x01\x10\x09\x20'
    assert b'bytes=32 source=getrandom guest-consumption=unverified' in err
    assert b'gpu-virgl close-ok=1' in err
    assert all(word not in err for word in (b'guest-gpr', b'guest-xmm', b'guest-read', b'guest-bytes=', b' rcx='))
    assert (tiny / 'disk.raw').read_bytes() == bytes(4096)
    stage = 'fresh stock input copy'
    assert shutil.disk_usage(D).free >= 5 * 1024 * 1024 * 1024
    (D / 'inputs').mkdir(mode=0o700)
    record['inputs'] = {}
    for name in EXPECTED:
        source = BASE / name if name.endswith('.ext4') else BASE / 'rootfs/boot' / name
        record['inputs'][name] = copy_original(source, name)
    stage = 'original loader composition: one instruction only'
    cmdline = ('console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 '
        'root=UUID=8f40a6a7-43c6-40df-8fe1-000000000002 ro rootwait '
        'systemd.unit=graphical.target nolapic noapic acpi=off hpet=disable')
    args = [binary, D / 'inputs/vmlinuz-6.8.0-151-generic',
        D / 'inputs/initrd.img-6.8.0-151-generic', '1536', '1', 'reference',
        '--profile16', '--native-kernel-zstd', '--rng-seed-host', '--rtc-host',
        '--net-user', '--gpu-virgl=gl', '--gpu-software-test', '--max-calls=1',
        '--progress=1', '--disk-ro=' + str(D / 'inputs/ubuntu-desktop.ext4'), '--cmdline=' + cmdline]
    out, err = run('original-kernel-one-instruction', args, 3, environment, 45)
    assert b'loads=4' in err and b'elf-sha256=f883f62f6ac4bc06f4e295f74f16fccf10eece84c249aee772b4297a70ddf390' in err
    assert b'rng-seed-host setup-type=9 bytes=32 source=getrandom' in err
    assert b'software-test=1 software-renderer=1' in err and b'connected-scanouts=0' in err
    assert b'retired=1' in err and b'calls=1' in err
    assert b'gpu-virgl close-ok=1' in err
    record['original_entry_control_scope'] = 'One original kernel instruction; no stock OS boot or userspace acceptance'
    record['cmdline'] = cmdline
    record['status'] = 'READY_FOR_REVIEW_WHOLE_GUEST_NOT_STARTED'
except BaseException as error:
    record['status'] = 'PREPARATION_FAILED'
    record['failed_stage'] = stage
    record['exception_type'] = type(error).__name__
    record['exception'] = str(error)
    (D / 'prepare-traceback.txt').write_text(traceback.format_exc())
    raise
finally:
    record['elapsed_seconds'] = time.monotonic() - t0
    record['end_utc'] = time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())
    write_json('prepare-result.json', record)
    print(json.dumps({'status': record.get('status'), 'failed_stage': record.get('failed_stage'),
                      'elapsed_seconds': record['elapsed_seconds'], 'directory': str(D)}))
