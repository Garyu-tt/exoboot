import unittest,sys,hashlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from nyx_boot_manifest import manifest

class Manifest(unittest.TestCase):
    def test_valid(self):
        image=bytearray(160);image[152:159]=b"GCTC195"
        self.assertEqual(manifest(image),hashlib.sha256(image).digest())
    def test_invalid(self):
        for image in (b"",bytes(160),bytes(152)+b"GCTCabc0"):
            with self.assertRaises(ValueError):manifest(image)
