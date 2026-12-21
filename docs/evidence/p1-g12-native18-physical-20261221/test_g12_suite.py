"""Offline-only G12 control regression suite with ephemeral synthetic fixtures."""
import argparse
import json
import os
from pathlib import Path
import socket
import shlex
import tempfile
import unittest
from unittest.mock import patch

import make_g12 as guest


HERE = Path(__file__).resolve().parent
MODULES = ('test_g12', 'test_g12_sender', 'test_collect_g12_capture',
           'test_g12_controls', 'test_g12_isolation', 'test_g12_status', 'test_g12_virtual', 'test_g12_boundary')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--with-archives', action='store_true')
    args = parser.parse_args()
    with patch.dict(os.environ, {}):
        os.environ.pop('G12_ARM_BUSYBOX', None)
        for name in ('G01_SAMPLE', 'G02_SAMPLE', 'G03_HELP_PREFIX'):
            if args.with_archives:
                guest.require(Path(os.environ[name]).exists(), name)
            else:
                os.environ.pop(name, None)
        for key, pin in (
                ('G12_CPIO', guest.CPIO),
                ('G12_BUSYBOX', '3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b'),
                ('G12_MUSL', 'cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647'),
                ('G12_READER', '3b650637d067dd8368decd64138cc674b8adfdf6eff653cb0a4d0cca5424d6b6')):
            original = Path(os.environ[key])
            guest.require(original.is_file() and not original.is_symlink() and
                          guest.digest(original.read_bytes()) == pin, 'offline fixture '+key)
            os.environ[key] = str(original.resolve(strict=True))
        with tempfile.TemporaryDirectory() as td:
            shim = Path(td)/'test-busybox'
            shim.write_text('#!/bin/sh\nexec '+shlex.join([os.environ['G12_MUSL'],os.environ['G12_BUSYBOX']])+' "$@"\n')
            shim.chmod(0o500)
            os.environ['G12_TEST_SHIM'] = str(shim.resolve())
            payload = guest.build(Path(os.environ['G12_CPIO']).read_bytes())
            seals = json.loads((HERE/'payloads.json').read_bytes())
            guest.require(set(payload) == set(seals), 'fixture set')
            for name, text in payload.items():
                data = text.encode('ascii')
                guest.require(seals[name] == dict(bytes=len(data),sha256=guest.digest(data)), name)
                (Path(td)/name).write_bytes(data)
            os.environ['G12_PAYLOAD_DIR'] = td
            with patch.object(socket.socket, 'connect', side_effect=AssertionError('network blocked')), \
                    patch.object(socket, 'getaddrinfo', side_effect=AssertionError('network blocked')):
                tests = unittest.defaultTestLoader.loadTestsFromNames(MODULES)
                result = unittest.TextTestRunner(verbosity=1).run(tests)
                expected = {'test_physical_help_block_only', 'test_archived_g01_frame_only',
                            'test_archived_g02_partial_is_not_g12'}
                if args.with_archives:
                    expected = set()
                skipped = {case.id().split('.')[-1] for case, _ in result.skipped}
                guest.require(result.wasSuccessful() and len(result.skipped) == len(expected) and
                              skipped == expected and result.testsRun == 82, 'offline suite')
                print(f'G12 controls PASS {82-len(expected)} offline checks, {len(expected)} excluded')


if __name__ == '__main__':
    main()
