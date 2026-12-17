#!/usr/bin/env python3
"""Synthetic parser fixtures; these are NOT bootable firmware or device tests."""
import hashlib
import io
from pathlib import Path
import struct
import sys
import zipfile

out = Path(sys.argv[1] if len(sys.argv) > 1 else 'tests/fixtures')
out.mkdir(parents=True, exist_ok=True)

def fixture(**kw):
    image = bytearray(1024)
    image[0x98:0x9c] = b'GCTC'
    image[0x9f] = kw.get('profile', 0x53)
    if kw.get('bad_magic'):
        image[0x98] = 0
    files = {
        'exoboot-payload.bin': b'SYNTHETIC-NONBOOTABLE-TEST-PAYLOAD' * 4,
        'bootloader/sys/exoboot-nyx.bin': bytes(image),
        'README.txt': b'EXOBOOT experimental test overlay\nSource commit: ' + b'a'*40 + b'\nSYNTHETIC TEST ONLY\n',
    }
    if kw.get('bad_revision'):
        files['README.txt'] = b'Source commit: not-a-commit\n'
    manifest = ''.join(hashlib.sha256(v).hexdigest() + '  ' + k + '\n' for k, v in sorted(files.items())).encode()
    files['SHA256SUMS.txt'] = manifest
    if kw.get('bad_sha'):
        files['bootloader/sys/exoboot-nyx.bin'] += b'x'
    if kw.get('traversal'):
        files['../outside'] = files.pop('exoboot-payload.bin')
    data = io.BytesIO()
    method = kw.get('method', zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(data, 'w', compression=method) as z:
        for name, payload in sorted(files.items()):
            info = zipfile.ZipInfo(name, (1980,1,1,0,0,0))
            info.compress_type = method
            info.external_attr = (0o120777 if kw.get('symlink') and name == 'README.txt' else 0o100644) << 16
            z.writestr(info, payload)
        if kw.get('duplicate'):
            z.writestr('README.txt', files['README.txt'])
    return data.getvalue()

cases = {
    'valid-deflate.zip': fixture(),
    'valid-stored.zip': fixture(method=zipfile.ZIP_STORED),
    'valid-native.zip': fixture(profile=0x4e),
    'valid-legacy.zip': fixture(profile=0),
    'reject-sha.zip': fixture(bad_sha=True),
    'reject-magic.zip': fixture(bad_magic=True),
    'reject-profile.zip': fixture(profile=0x88),
    'reject-revision.zip': fixture(bad_revision=True),
    'reject-traversal.zip': fixture(traversal=True),
    'reject-duplicate.zip': fixture(duplicate=True),
    'reject-symlink.zip': fixture(symlink=True),
}
good = cases['valid-deflate.zip']
cases['reject-truncated.zip'] = good[:-9]
cases['reject-appended.zip'] = good + b'hidden'
bad = bytearray(good)
bad[6] |= 1
cases['reject-encrypted.zip'] = bytes(bad)
bad = bytearray(good)
bad[14] ^= 0x40
cases['reject-local-crc.zip'] = bytes(bad)
bad = bytearray(good)
cd = bad.find(b'PK\x01\x02')
struct.pack_into('<I', bad, cd+24, 0x7fffffff)
cases['reject-bomb.zip'] = bytes(bad)
for name, data in cases.items():
    (out / name).write_bytes(data)
print(str(len(cases)) + ' synthetic fixture archives generated')
