# SPDX-License-Identifier: GPL-2.0-only
import io
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools" / "exoboot"))
import verify_profile14_v31_pair as pair


HEAD, CHECKOUT = "a" * 40, "b" * 40
NYX, RUNTIME = b"fixture nyx", b"fixture v3.1 runtime"


def zip_files(files):
    target = io.BytesIO()
    with ZipFile(target, "w") as archive:
        for name, body in files.items():
            archive.writestr(name, body)
    return target.getvalue()


def records(values):
    return "".join(f"{k}={v}\n" for k, v in values.items()).encode("ascii")


def candidate(provenance=None, link=None, nyx=NYX, manifest=None):
    prov = dict(source_commit=CHECKOUT, pr_head_commit=HEAD, workflow_run="99", run_attempt="1",
                profile=14, variant="cache-mmu-v3.1", qualification="lab-build-only",
                physical_switch="not-run")
    expected = dict(management_version=3, runtime_path=pair.RUNTIME_PATH,
                    runtime_sha256=pair.RUNTIME_SHA, progress_phase_max=19,
                    timeout_ms=600000, fan_duty=235, thermal_limit_c=70,
                    nyx_bytes=len(nyx), nyx_sha256=pair.digest(nyx))
    prov.update(provenance or {})
    expected.update(link or {})
    files = {pair.NYX: nyx, pair.LINK: records(expected), pair.PROVENANCE: records(prov)}
    files[pair.SUMS] = manifest if manifest is not None else "".join(
        f"{pair.digest(body)}  {name}\n" for name, body in files.items()).encode("ascii")
    return zip_files(files)


class Profile14V31Pair(unittest.TestCase):
    def setUp(self):
        patcher = patch.multiple(pair, NYX_BYTES=len(NYX), NYX_SHA=pair.digest(NYX),
                                 RUNTIME_BYTES=len(RUNTIME), RUNTIME_SHA=pair.digest(RUNTIME))
        patcher.start()
        self.addCleanup(patcher.stop)

    def check(self, nyx=None, runtime=None, **override):
        nyx = candidate() if nyx is None else nyx
        runtime = zip_files({pair.RUNTIME_MEMBER: RUNTIME}) if runtime is None else runtime
        with tempfile.TemporaryDirectory() as folder:
            np, rp = Path(folder) / "nyx.zip", Path(folder) / "runtime.zip"
            np.write_bytes(nyx)
            rp.write_bytes(runtime)
            args = dict(nyx_zip_sha=pair.digest(nyx), runtime_zip_sha=pair.digest(runtime),
                        head=HEAD, checkout=CHECKOUT, run="99", attempt="1")
            args.update(override)
            return pair.verify(np, rp, **args)

    def test_known_pair_is_build_only(self):
        result = self.check()
        self.assertEqual(result["physical_switch"], "not-run")
        self.assertEqual(result["qualification"], "lab-build-only")
        self.assertEqual(result["runtime_archive_member"], pair.RUNTIME_MEMBER)

    def test_wrong_outer_anchors(self):
        for key, value in (("nyx_zip_sha", "0" * 64), ("runtime_zip_sha", "0" * 64),
                           ("head", "c" * 40), ("checkout", "d" * 40),
                           ("run", "100"), ("attempt", "2")):
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.check(**{key: value})

    def test_stale_runtime_with_same_archive_name(self):
        archive = zip_files({pair.RUNTIME_MEMBER: b"x" * len(RUNTIME)})
        with self.assertRaisesRegex(ValueError, "Skrillex runtime differs"):
            self.check(runtime=archive)

    def test_receipt_cannot_promote_build(self):
        with self.assertRaisesRegex(ValueError, "qualification"):
            self.check(nyx=candidate(provenance={"physical_switch": "passed"}))
        with self.assertRaisesRegex(ValueError, "link receipt"):
            self.check(nyx=candidate(link={"runtime_path": pair.RUNTIME_MEMBER}))

    def test_changed_nyx_and_manifest(self):
        with self.assertRaisesRegex(ValueError, "Nyx bytes differ"):
            self.check(nyx=candidate(nyx=b"x" * len(NYX)))
        with self.assertRaisesRegex(ValueError, "manifest mismatch"):
            self.check(nyx=candidate(manifest=b"0" * 64 + b"  BUILD_INFO.txt\n"))

    def test_missing_runtime_and_wrong_nyx_package(self):
        with self.assertRaisesRegex(ValueError, "missing or duplicate"):
            self.check(runtime=zip_files({"different-name.bin": RUNTIME}))
        with self.assertRaisesRegex(ValueError, "four-member"):
            self.check(nyx=zip_files({"profile15.bin": NYX}))
