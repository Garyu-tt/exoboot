# SPDX-License-Identifier: GPL-2.0-only
import subprocess
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "tools/exoboot/check_profile15_nyx_assets.sh"
VARIANTS = ("native-v4", "native-fixed128", "native-profile", "native-live", "native-timed")


def paths(variant):
    binary = f"skrillex/linux-direct-elf4-{variant}.bin"
    return [binary, binary + ".part"]


class NyxAssetGuard(unittest.TestCase):
    def check_image(self, variant, names, status=0):
        with tempfile.TemporaryDirectory() as tmp:
            inspector = Path(tmp) / "inspector"
            inspector.write_text(f'#!/bin/sh\n[ "$1" = -a ] || exit 64\ncat "$2"\nexit {status}\n')
            inspector.chmod(0o755)
            image = Path(tmp) / "nyx.bin"
            image.write_text("\n".join(names) + "\n")
            return subprocess.run(
                ["sh", str(SCRIPT), str(inspector), variant, str(image)],
                capture_output=True, text=True, check=False,
            )

    def test_each_selected_pair_without_extra_native_paths(self):
        for selected in VARIANTS:
            with self.subTest(selected=selected):
                out = self.check_image(selected, paths(selected) + ["unrelated asset"])
                self.assertEqual(out.returncode, 0, out.stderr)

    def test_unqualified_and_other_native_paths_are_rejected(self):
        for selected in VARIANTS:
            other = tuple(v for v in VARIANTS if v != selected)
            for variant in (*other, "native-next.dev"):
                for unexpected in paths(variant):
                    with self.subTest(selected=selected, unexpected=unexpected):
                        out = self.check_image(selected, paths(selected) + [unexpected])
                        self.assertNotEqual(out.returncode, 0)
                        self.assertIn(unexpected, out.stderr)

    def test_unknown_cannot_be_selected_and_partial_results_fail(self):
        out = self.check_image("native-next.dev", paths("native-next.dev"))
        self.assertEqual(out.returncode, 2)
        for selected in VARIANTS:
            with self.subTest(selected=selected):
                self.assertNotEqual(self.check_image(selected, paths(selected)[:1]).returncode, 0)
                self.assertNotEqual(self.check_image(selected, paths(selected), status=17).returncode, 0)
