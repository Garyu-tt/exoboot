# SPDX-License-Identifier: GPL-2.0-only
import hashlib
import os
import subprocess
import tempfile
import textwrap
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


class Profile15BuildReceipt(unittest.TestCase):
    def exercise(self, selector, source="a" * 40, corrupt=False, missing_map=False):
        workflow = SCRIPT.parents[2] / ".github/workflows/exoboot-profile15-native.yml"
        step = workflow.read_text().split("      - name: Record Profile15 build-only receipt\n", 1)[1]
        shell = step.split("        run: |\n", 1)[1].split("      - uses:", 1)[0]
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            kit = root / "output"
            kit.mkdir()
            linker = root / "build/nyx/nyx.map"
            linker.parent.mkdir(parents=True)
            if not missing_map:
                linker.write_bytes(b"test linker map")
            nyx = kit / "nyx.bin"
            nyx.write_bytes(b"local synthetic Nyx")
            digest = hashlib.sha256(nyx.read_bytes()).hexdigest()
            (kit / "PROFILE15_SHA256SUMS").write_text(
                f"{'0' * 64 if corrupt else digest}  output/nyx.bin\n"
            )
            # Receipt generation must not reopen the checkout using Git.
            git = root / "git"
            git.write_text("#!/bin/sh\nexit 127\n")
            git.chmod(0o755)
            env = dict(os.environ, PATH=f"{root}:{os.environ['PATH']}",
                       GITHUB_SHA="a" * 40, PROFILE15_SOURCE_COMMIT=source,
                       PROFILE15_PR_HEAD="b" * 40,
                       PROFILE15_MATRIX_VALUE=selector, GITHUB_RUN_ID="921",
                       GITHUB_RUN_ATTEMPT="2")
            out = subprocess.run(["bash", "-c", textwrap.dedent(shell)], cwd=root,
                                 env=env, capture_output=True, text=True, check=False)
            info = kit / "PROFILE15_BUILD_INFO.txt"
            receipt = kit / "PROFILE15_RECEIPT_SHA256SUMS"
            if out.returncode != 0:
                self.assertFalse(info.exists())
                self.assertFalse(receipt.exists())
                return None
            self.assertEqual(out.stderr, "")
            records = dict(line.split("=", 1) for line in info.read_text().splitlines())
            self.assertEqual(records["source_commit"], "a" * 40)
            self.assertEqual(records["pr_head_commit"], "b" * 40)
            self.assertEqual(records["workflow_run"], "921")
            self.assertEqual(records["run_attempt"], "2")
            self.assertEqual(records["qualification"], "lab-build-only")
            self.assertEqual(records["physical_switch"], "not-run")
            self.assertEqual(records["nyx_sha256"], digest)
            self.assertEqual(int(records["nyx_bytes"]), nyx.stat().st_size)
            self.assertEqual(records["link_map_sha256"], hashlib.sha256(linker.read_bytes()).hexdigest())
            self.assertEqual(len(receipt.read_text().splitlines()), 3)
            return records["variant"]

    def test_only_two_profile15_variants_have_build_only_receipts(self):
        self.assertEqual(self.exercise("0"), "native-v4")
        self.assertEqual(self.exercise("1"), "native-fixed128")
        self.assertIsNone(self.exercise("2"))

    def test_mismatch_or_missing_artifact_fails_before_receipt(self):
        self.assertIsNone(self.exercise("0", source="c" * 40))
        self.assertIsNone(self.exercise("0", source=""))
        self.assertIsNone(self.exercise("0", corrupt=True))
        self.assertIsNone(self.exercise("1", missing_map=True))
