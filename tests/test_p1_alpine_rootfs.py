#!/usr/bin/env python3
"""Check rootfs path rejection and exact preservation before cpio packaging."""
import importlib.util
import io
from pathlib import Path
import tarfile
import unittest

spec = importlib.util.spec_from_file_location("p1_alpine",
    Path(__file__).resolve().parents[1] / "tools/p1/make-alpine-rootfs.py")
p1 = importlib.util.module_from_spec(spec)
spec.loader.exec_module(p1)


def archive(items):
    out = io.BytesIO()
    with tarfile.open(fileobj=out, mode="w:gz") as tar:
        for name, kind, payload in items:
            info = tarfile.TarInfo(name)
            info.uid, info.gid, info.mtime, info.mode = 17, 29, 1735689600, 0o750
            info.type = kind
            if kind == tarfile.SYMTYPE:
                info.linkname = payload.decode()
            elif kind == tarfile.REGTYPE:
                info.size = len(payload)
            tar.addfile(info, io.BytesIO(payload) if kind == tarfile.REGTYPE else None)
    return out.getvalue()


class RootfsTests(unittest.TestCase):
    def test_file_bytes_owner_permissions_and_timestamp_preserved(self):
        data = b"\x00complete\xffpayload\n"
        tree = p1.read_distribution(archive([("./bin", tarfile.DIRTYPE, b""),
                                              ("./bin/tool", tarfile.REGTYPE, data)]))
        self.assertEqual(tree["bin/tool"]["data"], data)
        self.assertEqual(tree["bin/tool"]["mode"], 0o100750)
        self.assertEqual((tree["bin/tool"]["uid"], tree["bin/tool"]["gid"],
                          tree["bin/tool"]["mtime"]), (17, 29, 1735689600))

    def test_traversal_and_absolute_names_rejected(self):
        for name in ("../outside", "/etc/passwd", "bin/../../outside"):
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "unsafe"):
                p1.read_distribution(archive([(name, tarfile.REGTYPE, b"x")]))

    def test_parent_symlink_cannot_redirect_unpacking(self):
        with self.assertRaisesRegex(ValueError, "not a directory"):
            p1.read_distribution(archive([("bin", tarfile.SYMTYPE, b"/elsewhere"),
                                           ("bin/tool", tarfile.REGTYPE, b"x")]))

    def test_duplicate_normalized_names_rejected(self):
        with self.assertRaisesRegex(ValueError, "duplicate"):
            p1.read_distribution(archive([("./tool", tarfile.REGTYPE, b"a"),
                                           ("tool", tarfile.REGTYPE, b"b")]))

    def test_overlay_cannot_replace_distribution_file(self):
        tree = p1.read_distribution(archive([("init", tarfile.REGTYPE, b"original")]))
        with self.assertRaisesRegex(ValueError, "refusing to replace"):
            p1.add(tree, "init", 0o100755, b"changed")
        self.assertEqual(tree["init"]["data"], b"original")


if __name__ == "__main__":
    unittest.main()
