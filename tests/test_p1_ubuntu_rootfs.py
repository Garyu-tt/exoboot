#!/usr/bin/env python3
"""Check original usrmerge and hardlink inode semantics in the newc image."""
import importlib.util
import io
from pathlib import Path
import tarfile
import unittest

spec = importlib.util.spec_from_file_location("ubuntu_packer",
    Path(__file__).resolve().parents[1] / "tools/p1/make-ubuntu-rootfs.py")
p1 = importlib.util.module_from_spec(spec)
spec.loader.exec_module(p1)


def archive(entries):
    output = io.BytesIO()
    with tarfile.open(fileobj=output, mode="w:gz") as tar:
        for name, kind, value in entries:
            member = tarfile.TarInfo(name)
            member.type = kind
            member.mode, member.uid, member.gid, member.mtime = 0o755, 11, 12, 1234
            if kind in (tarfile.SYMTYPE, tarfile.LNKTYPE):
                member.linkname = value
            elif kind == tarfile.REGTYPE:
                member.size = len(value)
            tar.addfile(member, io.BytesIO(value) if kind == tarfile.REGTYPE else None)
    return output.getvalue()


def read_newc(data):
    """Independent wire parser: return inode, link count, mode and payload."""
    offset, result = 0, {}
    while True:
        assert data[offset:offset + 6] == b"070701"
        fields = [int(data[offset + 6 + n * 8:offset + 14 + n * 8], 16) for n in range(13)]
        name = data[offset + 110:offset + 110 + fields[11] - 1].decode()
        offset = (offset + 110 + fields[11] + 3) & ~3
        payload = data[offset:offset + fields[6]]
        offset = (offset + fields[6] + 3) & ~3
        if name == "TRAILER!!!":
            return result
        result[name] = (fields[0], fields[4], fields[1], fields[2], fields[3], payload)


class UbuntuArchiveTests(unittest.TestCase):
    def test_usrmerge_symlink_and_real_hardlink_inode_preserved(self):
        source = archive([("usr", tarfile.DIRTYPE, ""), ("usr/bin", tarfile.DIRTYPE, ""),
                          ("bin", tarfile.SYMTYPE, "usr/bin"),
                          ("usr/bin/a", tarfile.REGTYPE, b"original executable\x00\xff"),
                          ("usr/bin/z", tarfile.LNKTYPE, "usr/bin/a")])
        tree = p1.read_distribution(source)
        image = read_newc(p1.pack(tree))
        self.assertEqual(image["bin"][-1], b"usr/bin")
        self.assertEqual(image["usr/bin/a"][:5], image["usr/bin/z"][:5])
        self.assertEqual(image["usr/bin/a"][1], 2)
        self.assertEqual(image["usr/bin/a"][-1], b"")
        self.assertEqual(image["usr/bin/z"][-1], b"original executable\x00\xff")
        self.assertEqual(tree["usr/bin/a"]["data"], tree["usr/bin/z"]["data"])

    def test_cycle_missing_and_symlink_hardlink_targets_rejected(self):
        for entries in ([('a', tarfile.LNKTYPE, 'b'), ('b', tarfile.LNKTYPE, 'a')],
                        [('a', tarfile.LNKTYPE, 'missing')],
                        [('a', tarfile.LNKTYPE, 'b'), ('b', tarfile.SYMTYPE, '/elsewhere')]):
            with self.subTest(entries=entries), self.assertRaises(ValueError):
                p1.read_distribution(archive(entries))

    def test_symlink_parent_absolute_and_traversal_paths_rejected(self):
        for entries in ([('bin', tarfile.SYMTYPE, 'usr/bin'), ('bin/tool', tarfile.REGTYPE, b'x')],
                        [('/etc/file', tarfile.REGTYPE, b'x')],
                        [('../file', tarfile.REGTYPE, b'x')],
                        [('a', tarfile.LNKTYPE, '../file')]):
            with self.subTest(entries=entries), self.assertRaises(ValueError):
                p1.read_distribution(archive(entries))

    def test_overlay_cannot_replace_original_file(self):
        tree = p1.read_distribution(archive([('init', tarfile.REGTYPE, b'original')]))
        with self.assertRaisesRegex(ValueError, 'refusing to replace'):
            p1.add(tree, 'init', 0o100755, b'overlay')
        self.assertEqual(tree['init']['data'], b'original')


if __name__ == '__main__':
    unittest.main()
