#!/usr/bin/env python3
"""Portable R20 hashing and fail-closed checks; never invokes a compiler."""
import contextlib
import importlib.util
import io
import json
from pathlib import Path, PurePosixPath, PureWindowsPath
import tempfile
import unittest
from unittest.mock import patch


GATE_SCRIPT = Path(__file__).resolve().parents[1] / 'companion/scripts/review_gate.py'
spec = importlib.util.spec_from_file_location('companion_review_gate', GATE_SCRIPT)
gate = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gate)

FIXTURES = {
    'CMakeLists.txt': b'cmake fixture\n',
    'DEPENDENCIES.lock.json': b'{}\n',
    'cmake/windows-x64.cmake': b'set(CMAKE_SYSTEM_NAME Windows)\n',
    'include/Zebra.h': b'Zebra\0',
    'include/a.h': b'a-header\n',
    'include/a/z.h': b'nested-header\n',
    'include/alpha.h': b'alpha\n',
    'src/ui.cpp': b'// fixture\n',
}
# Golden SHA256 of path/NUL/raw-file-SHA records in this explicit order:
# CMakeLists.txt, DEPENDENCIES.lock.json, cmake/windows-x64.cmake,
# include/Zebra.h, include/a.h, include/a/z.h, include/alpha.h, src/ui.cpp.
EXPECTED_DIGEST = 'dc7816664d2737b56dffc46458ab5630fba22ae02d08b7d159ca06e9f47769a8'


class OrderedPath:
    """Real file I/O with either pathlib ordering, on either test host."""
    def __init__(self, path, flavour):
        self.path, self.flavour = path, flavour

    def __truediv__(self, name):
        return OrderedPath(self.path / name, self.flavour)

    def __hash__(self):
        return hash((self.path, self.flavour))

    def __eq__(self, other):
        return isinstance(other, OrderedPath) and (
            self.path, self.flavour) == (other.path, other.flavour)

    def __lt__(self, other):
        return self.flavour(self.path.as_posix()) < other.flavour(other.path.as_posix())

    @property
    def parts(self):
        return self.flavour(self.path.as_posix()).parts

    @property
    def suffix(self):
        return self.path.suffix

    def is_file(self):
        return self.path.is_file()

    def read_bytes(self):
        return self.path.read_bytes()

    def rglob(self, pattern):
        return (OrderedPath(path, self.flavour) for path in self.path.rglob(pattern))

    def relative_to(self, root):
        return self.flavour(self.path.relative_to(root.path).as_posix())


class ReviewGateTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        for name, data in FIXTURES.items():
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        self.record = self.root / 'review/R20.json'
        patched = patch.multiple(gate, ROOT=self.root, GATE=self.record)
        patched.start()
        self.addCleanup(patched.stop)

    def approve(self, approved=True):
        self.record.parent.mkdir(exist_ok=True)
        self.record.write_text(json.dumps({
            'approved_for_preview_build': approved,
            'source_sha256': EXPECTED_DIGEST,
        }))
        return self.record.read_bytes()

    def check(self):
        with patch('sys.argv', ['review_gate.py', '--check']):
            gate.main()

    def test_digest_uses_one_canonical_order_for_both_path_flavours(self):
        for flavour in (PurePosixPath, PureWindowsPath):
            with self.subTest(flavour=flavour.__name__), patch.object(
                    gate, 'ROOT', OrderedPath(self.root, flavour)):
                self.assertEqual(gate.digest(), EXPECTED_DIGEST)

    def test_approved_unchanged_files_pass_without_rewriting_record(self):
        original = self.approve()
        with contextlib.redirect_stdout(io.StringIO()) as output:
            self.check()
        self.assertIn(EXPECTED_DIGEST, output.getvalue())
        self.assertEqual(self.record.read_bytes(), original)

    def test_changed_file_fails_without_rewriting_record(self):
        original = self.approve()
        (self.root / 'include/alpha.h').write_bytes(b'changed\n')
        with self.assertRaisesRegex(SystemExit, 'Source changed after R20 review'):
            self.check()
        self.assertEqual(self.record.read_bytes(), original)

    def test_unapproved_record_fails(self):
        original = self.approve(approved=False)
        with self.assertRaisesRegex(SystemExit, 'Source changed after R20 review'):
            self.check()
        self.assertEqual(self.record.read_bytes(), original)

    def test_missing_record_fails_without_creating_one(self):
        with self.assertRaisesRegex(SystemExit, 'R20 has not been reviewed'):
            self.check()
        self.assertFalse(self.record.exists())


if __name__ == '__main__':
    unittest.main()
