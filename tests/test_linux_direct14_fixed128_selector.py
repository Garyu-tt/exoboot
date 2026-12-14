# SPDX-License-Identifier: GPL-2.0-only
"""Check the Profile15 selector while parsing Make, without building firmware."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SELECTOR = "EXO_R228_PROFILE15_FIXED128"
NATIVE = "EXO_R228_PROFILE15_NATIVE"


@unittest.skipUnless(shutil.which("make"), "GNU Make required")
class Fixed128Selector(unittest.TestCase):
    def probe(self, selector=None, native=True, inherited=False):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "base_rules").touch()
            probe = root / "probe.mk"
            probe.write_text('selector-probe:\n\t@echo "$(CUSTOMDEFINES)"\n')
            env = {"PATH": os.environ.get("PATH", os.defpath), "LC_ALL": "C"}
            options = []
            if selector is not None:
                if inherited:
                    env[SELECTOR] = selector
                else:
                    options.append(f"{SELECTOR}={selector}")
            return subprocess.run(
                ["make", "-s", "-C", str(ROOT / "nyx"), "-f", "Makefile",
                 "-f", str(probe), f"DEVKITARM={root}", "NYXECHO=1",
                 "EXO_AB_TRIAL_HOLD=1", "EXO_CCPLEX_CHECKED_POWER=1",
                 f"{NATIVE}={int(native)}", *options, "selector-probe"],
                env=env, capture_output=True, text=True, check=False, timeout=10,
            )

    def test_unset_zero_and_one_preserve_selection(self):
        v4 = "-D" + NATIVE
        fixed = "-D" + SELECTOR
        for requested, inherited in ((None, False), ("0", False), ("1", False),
                                     ("0", True), ("1", True)):
            with self.subTest(requested=requested, inherited=inherited):
                result = self.probe(requested, inherited=inherited)
                self.assertEqual(result.returncode, 0, result.stderr)
                definitions = result.stdout.split()
                self.assertIn(v4, definitions)
                self.assertEqual(fixed in definitions, requested == "1")
        legacy = self.probe(native=False)
        self.assertEqual(legacy.returncode, 0, legacy.stderr)
        self.assertTrue({v4, fixed}.isdisjoint(legacy.stdout.split()))
        rejected = self.probe("1", native=False)
        self.assertNotEqual(rejected.returncode, 0)
        self.assertIn(f"{SELECTOR} requires {NATIVE}=1", rejected.stderr)

    def test_invalid_explicit_value_does_not_fall_back_to_v4(self):
        for bad in ("", "on", "true", "01", "2", "0 1", "%"):
            for inherited in (False, True):
                with self.subTest(bad=bad, inherited=inherited):
                    result = self.probe(bad, inherited=inherited)
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn(f"{SELECTOR} must be 0 or 1", result.stderr)
                    self.assertEqual(result.stdout, "")


if __name__ == "__main__":
    unittest.main()
