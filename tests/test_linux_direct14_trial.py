"""Narrow host checks for the optional protected-A Profile14 trial policy."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SELECTOR = "EXO_R228_PROFILE14_TRIAL_B"
PROFILES = ("EXO_R228_PROFILE14_LAB", "EXO_R228_PROFILE14_DIAGNOSTIC",
            "EXO_R228_PROFILE14_CACHE_MMU")
PREREQUISITES = ("EXO_R228_PROFILE14_LAB", "EXO_AB_TRIAL_HOLD",
                 "EXO_CCPLEX_CHECKED_POWER")


class Profile14TrialPolicy(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="ld14-trial-")
        self.addCleanup(self.temporary.cleanup)
        self.work = Path(self.temporary.name)
        self.compiler = shlex.split(os.environ.get("CC", "cc"))

    def compile_and_run(self, source, defines=()):
        output = self.work / "policy"
        command = self.compiler + ["-std=c11", "-O2", "-Wall", "-Wextra",
            "-Werror", "-UNDEBUG", "-fsanitize=undefined",
            "-fno-sanitize-recover=all"]
        command += ["-D" + define for define in defines]
        built = subprocess.run(command + [str(ROOT / source), "-o", str(output)],
                               capture_output=True, text=True, timeout=30)
        self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
        ran = subprocess.run([str(output)], capture_output=True, text=True, timeout=10)
        self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
        self.assertIn("PASS", ran.stdout)

    def test_journal_lifecycle_in_both_modes(self):
        for defines in ((), (*PREREQUISITES, SELECTOR + "=1")):
            with self.subTest(defines=defines):
                self.compile_and_run("tests/exoboot_linux_direct14_trial.c", defines)

    def test_existing_default_policies(self):
        for source in ("tests/exoboot_linux_direct14_lab.c",
                       "tests/exoboot_linux_direct14_assets.c"):
            with self.subTest(source=source):
                self.compile_and_run(source)

    def make_flags(self, assignments):
        # Empty base_rules plus a separate inert target parse the real Makefile
        # without calling a cross compiler, building objects or touching output.
        sdk = self.work / "sdk"
        sdk.mkdir(exist_ok=True)
        (sdk / "base_rules").write_text("")
        probe = self.work / "probe.mk"
        probe.write_text(".PHONY: policy-flags\npolicy-flags:\n"
                         "\t@$(info POLICY_FLAGS=$(CUSTOMDEFINES))\n\t@:\n")
        environment = {key: value for key, value in os.environ.items()
                       if not key.startswith("EXO_") and key not in
                       ("MAKEFLAGS", "MFLAGS", "GNUMAKEFLAGS")}
        command = ["make", "--no-print-directory", "-f", "Makefile", "-f", str(probe),
                   "policy-flags", "DEVKITARM=" + str(sdk), "NYXECHO=:",
                   "BUILDDIR=" + str(self.work / "objects"),
                   "OUTPUTDIR=" + str(self.work / "output"), *assignments]
        return subprocess.run(command, cwd=ROOT / "nyx", env=environment,
                              capture_output=True, text=True, timeout=10)

    def test_make_omitted_and_zero_preserve_flags(self):
        variants = [()] + [(profile + "=1", "EXO_AB_TRIAL_HOLD=1",
                           "EXO_CCPLEX_CHECKED_POWER=1") for profile in PROFILES]
        for variant in variants:
            with self.subTest(variant=variant):
                omitted = self.make_flags(variant)
                zero = self.make_flags((*variant, SELECTOR + "=0"))
                self.assertEqual(omitted.returncode, 0, omitted.stderr)
                self.assertEqual(zero.returncode, 0, zero.stderr)
                self.assertEqual(omitted.stdout, zero.stdout)
                self.assertNotIn("-D" + SELECTOR, omitted.stdout)
                if variant:
                    enabled = self.make_flags((*variant, SELECTOR + "=1"))
                    self.assertEqual(enabled.returncode, 0, enabled.stderr)
                    self.assertIn("-D" + SELECTOR + "=1", enabled.stdout)
                    for required in PREREQUISITES:
                        self.assertIn("-D" + required, enabled.stdout)

    def test_make_refuses_invalid_or_unprotected_selection(self):
        complete = (PROFILES[2] + "=1", "EXO_AB_TRIAL_HOLD=1",
                    "EXO_CCPLEX_CHECKED_POWER=1")
        for bad in ("", "on", "true", "2", "01", "-1"):
            with self.subTest(value=bad):
                result = self.make_flags((*complete, SELECTOR + "=" + bad))
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(SELECTOR + " must be 0 or 1", result.stderr)
        for missing in range(len(complete)):
            with self.subTest(missing=complete[missing]):
                args = tuple(value for i, value in enumerate(complete) if i != missing)
                result = self.make_flags((*args, SELECTOR + "=1"))
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("requires", result.stderr)

    def test_header_refuses_missing_compile_guards(self):
        header = '#include "exoboot/remote/linux_direct14_trial.h"\n'
        complete = (*PREREQUISITES, SELECTOR + "=1")
        for missing in range(len(PREREQUISITES)):
            defines = tuple(value for i, value in enumerate(complete) if i != missing)
            result = subprocess.run(self.compiler + ["-std=c11", "-Werror", "-I", str(ROOT),
                *["-D" + value for value in defines], "-x", "c", "-fsyntax-only", "-"],
                input=header, capture_output=True, text=True, timeout=10)
            self.assertNotEqual(result.returncode, 0, defines)
            self.assertIn("protected-A Profile14 trial requires", result.stderr)

    def test_gui_uses_actual_handoff_and_never_enables_confirmation(self):
        gui = (ROOT / "nyx/nyx_gui/frontend/gui.c").read_text()
        tick = gui.split("static void _exo_boot_confirm_tick(void)", 1)[1]
        tick = tick.split("if(!nb_valid(&handoff)", 1)[0]
        self.assertIn("((u8 *)&ab)[i]=nyx_str->rsdv0[AB_HANDOFF_OFFSET+i]", tick)
        self.assertIn("if(ab_valid(&ab)&&ab.trial!=AB_NONE)", tick)
        self.assertIn("marker=nyx_str->rsdv0[AB_RUNTIME_OFFSET]", tick)
        self.assertIn("if(!ab_auto_confirm_allowed(&ab,marker,0u))", tick)
        hold = tick.split("if(!ab_auto_confirm_allowed(&ab,marker,0u)){", 1)[1]
        hold = hold.split("if(ab_confirm_begin", 1)[0]
        self.assertIn("linux_direct14_asset_trial_allowed(&ab,marker)", hold)
        self.assertIn("linux_direct14_lab_trial_allowed(&ab,marker)", hold)
        self.assertIn("return;", hold)


if __name__ == "__main__":
    unittest.main()
