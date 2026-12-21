"""Offline-only G08 control regression suite with ephemeral synthetic fixtures."""
import json
import os
from pathlib import Path
import socket
import tempfile
import unittest
from unittest.mock import patch

import make_g08 as guest


HERE = Path(__file__).resolve().parent
MODULES = ('test_g08', 'test_g08_sender', 'test_collect_g08_capture',
           'test_g08_controls', 'test_g08_isolation', 'test_g08_status')


def main():
    # Keep optional private archives and ARM execution outside this test run.
    with patch.dict(os.environ, {}):
        for name in ('G01_SAMPLE', 'G02_SAMPLE', 'G03_HELP_PREFIX', 'G08_ARM_BUSYBOX'):
            os.environ.pop(name, None)
        for key, pin in (
                ('G08_CPIO', guest.CPIO),
                ('G08_BUSYBOX', '3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b'),
                ('G08_MUSL', 'cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647'),
                ('G08_READER', '3b650637d067dd8368decd64138cc674b8adfdf6eff653cb0a4d0cca5424d6b6')):
            original = Path(os.environ[key])
            guest.require(original.is_file() and not original.is_symlink() and
                          guest.digest(original.read_bytes()) == pin, 'offline fixture '+key)
            os.environ[key] = str(original.resolve(strict=True))
        with tempfile.TemporaryDirectory() as td:
            payload = guest.build(Path(os.environ['G08_CPIO']).read_bytes())
            seals = json.loads((HERE/'payloads.json').read_bytes())
            guest.require(set(payload) == set(seals), 'fixture set')
            for name, text in payload.items():
                data = text.encode('ascii')
                guest.require(seals[name] == dict(bytes=len(data),sha256=guest.digest(data)), name)
                (Path(td)/name).write_bytes(data)
            os.environ['G08_PAYLOAD_DIR'] = td
            with patch.object(socket.socket, 'connect', side_effect=AssertionError('network blocked')), \
                    patch.object(socket, 'getaddrinfo', side_effect=AssertionError('network blocked')):
                tests = unittest.defaultTestLoader.loadTestsFromNames(MODULES)
                result = unittest.TextTestRunner(verbosity=1).run(tests)
                expected = {'test_physical_help_block_only', 'test_archived_g01_frame_only',
                            'test_archived_g02_partial_is_not_g08'}
                skipped = {case.id().split('.')[-1] for case, _ in result.skipped}
                guest.require(result.wasSuccessful() and len(result.skipped) == 3 and
                              skipped == expected and result.testsRun == 71, 'offline suite')
                print('G08 controls PASS 68 offline checks, 3 archive-only cases excluded')


if __name__ == '__main__':
    main()
