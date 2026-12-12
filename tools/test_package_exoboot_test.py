import io
import unittest
import zipfile
from package_exoboot_test import package, sha, REQUIRED

REV = "1" * 40

def fixture(names):
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w") as z:
        for name in names:
            z.writestr(name, name.encode())
    return buf.getvalue()

class PackageTests(unittest.TestCase):
    def test_exact_overlay_and_reproducibility(self):
        raw = fixture(sorted(REQUIRED))
        result = package(raw, sha(raw), REV)
        self.assertEqual(result, package(raw, sha(raw), REV))
        with zipfile.ZipFile(io.BytesIO(result)) as z:
            self.assertEqual(set(z.namelist()), {
                "exoboot-payload.bin", "bootloader/sys/exoboot-nyx.bin",
                "README.txt", "SHA256SUMS.txt"})
            self.assertEqual(z.read("exoboot-payload.bin"), b"hekate.bin")
            self.assertEqual(z.read("bootloader/sys/exoboot-nyx.bin"), b"nyx.bin")
            readme = z.read("README.txt").decode().splitlines()
            self.assertIn(f"Packaging input ZIP SHA-256: {sha(raw)}", readme)
            self.assertFalse(any("CI firmware artifact" in line for line in readme))
            self.assertIsNone(z.testzip())
            for line in z.read("SHA256SUMS.txt").decode().splitlines():
                digest, name = line.split("  ", 1)
                self.assertEqual(digest, sha(z.read(name)))

    def test_reports_distinct_ci_and_repack_digests(self):
        raw = fixture(sorted(REQUIRED))
        digest = "a" * 64
        self.assertNotEqual(digest, sha(raw))
        result = package(raw, sha(raw), REV, ci_artifact_sha256=digest)
        self.assertEqual(result, package(raw, sha(raw), REV, ci_artifact_sha256="sha256:" + digest.upper()))
        with zipfile.ZipFile(io.BytesIO(result)) as z:
            lines = z.read("README.txt").decode().splitlines()
            self.assertIn(f"Packaging input ZIP SHA-256: {sha(raw)}", lines)
            self.assertIn(f"CI firmware artifact SHA-256 (from upload): {digest}", lines)

    def test_rejects_invalid_ci_artifact_digest(self):
        raw = fixture(sorted(REQUIRED))
        for digest in ("", "a" * 63, "z" * 64, "a" * 64 + "\n"):
            with self.subTest(digest=digest), self.assertRaisesRegex(ValueError, "invalid CI"):
                package(raw, sha(raw), REV, ci_artifact_sha256=digest)

    def test_bad_hash(self):
        raw = fixture(sorted(REQUIRED))
        with self.assertRaises(ValueError):
            package(raw, "0" * 64, REV)

    def test_extra_path(self):
        raw = fixture(sorted(REQUIRED) + ["../update.bin"])
        with self.assertRaises(ValueError):
            package(raw, sha(raw), REV)

    def test_missing_member(self):
        raw = fixture(sorted(REQUIRED - {"nyx.bin"}))
        with self.assertRaises(ValueError):
            package(raw, sha(raw), REV)

    def test_bad_revision(self):
        raw = fixture(sorted(REQUIRED))
        with self.assertRaises(ValueError):
            package(raw, sha(raw), "unknown")

if __name__ == "__main__":
    unittest.main()
