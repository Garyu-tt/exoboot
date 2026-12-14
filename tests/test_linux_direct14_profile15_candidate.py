# SPDX-License-Identifier: GPL-2.0-only
import io
from pathlib import Path
import sys
import tempfile
import unittest
import warnings
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools" / "exoboot"))
import verify_profile15_candidate as candidate


HEAD = "a" * 40
CHECKOUT = "b" * 40


def archive(values=None, change_image=False, change_map=False, duplicate=False, extra=False):
    info, image, link_map = candidate.INFO, candidate.IMAGE, candidate.LINK_MAP
    image_sum, receipt_sum = candidate.IMAGE_SUM, candidate.RECEIPT_SUM
    files = {image: b"dummy lab image", link_map: b"dummy linker map"}
    digest = candidate.sha256(files[image])
    fields = dict(source_commit=CHECKOUT, pr_head_commit=HEAD, workflow_run="91",
                  run_attempt="2", profile="15", variant="native-fixed128",
                  qualification="lab-build-only", physical_switch="not-run",
                  nyx_bytes=str(len(files[image])), nyx_sha256=digest,
                  link_map_sha256=candidate.sha256(files[link_map]))
    fields.update(values or {})
    files[info] = "".join(f"{key}={value}\n" for key, value in fields.items()).encode("ascii")
    files[image_sum] = f"{digest}  {image}\n".encode("ascii")
    files[receipt_sum] = "".join(f"{candidate.sha256(files[name])}  {name}\n"
                                 for name in sorted(candidate.BINDS)).encode("ascii")
    if change_image:
        files[image] += b" changed"
    if change_map:
        files[link_map] += b" changed"
    stream = io.BytesIO()
    with ZipFile(stream, "w") as zipped:
        for name, data in files.items():
            zipped.writestr(name, data)
        if duplicate:
            with warnings.catch_warnings():
                warnings.simplefilter("ignore", UserWarning)
                zipped.writestr(info, files[info])
        if extra:
            zipped.writestr("unexpected.txt", "not part of the build receipt")
    return stream.getvalue()


class VerifyProfile15Candidate(unittest.TestCase):
    def check(self, data, **overrides):
        parameters = dict(archive_sha=candidate.sha256(data), variant="native-fixed128",
                          head=HEAD, checkout=CHECKOUT, run="91", attempt="2")
        parameters.update(overrides)
        with tempfile.TemporaryDirectory() as fd:
            path = Path(fd) / "candidate.zip"
            path.write_bytes(data)
            return candidate.verify(path, **parameters)

    def test_exact_expected_build_only_artifact(self):
        self.assertEqual(self.check(archive())["physical_switch"], "not-run")
        self.assertEqual(self.check(archive(dict(variant="native-v4")), variant="native-v4")
                         ["qualification"], "lab-build-only")

    def test_external_anchors_are_mandatory_and_independent(self):
        for key, value, error in (
                ("archive_sha", "1" * 64, "archive SHA-256 mismatch"),
                ("variant", "native-v4", "mismatch: variant"),
                ("head", "c" * 40, "mismatch: pr_head_commit"),
                ("checkout", "c" * 40, "mismatch: source_commit"),
                ("run", "92", "mismatch: workflow_run"),
                ("attempt", "3", "mismatch: run_attempt")):
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, error):
                self.check(archive(), **{key: value})

    def test_detects_repacked_asset_or_map(self):
        with self.assertRaisesRegex(ValueError, "Nyx checksum mismatch"):
            self.check(archive(change_image=True))
        with self.assertRaisesRegex(ValueError, "receipt checksum mismatch"):
            self.check(archive(change_map=True))

    def test_rejects_unexpected_or_duplicate_members(self):
        for mode in ("extra", "duplicate"):
            with self.subTest(mode=mode), self.assertRaisesRegex(ValueError, "archive members"):
                self.check(archive(**{mode: True}))

    def test_rejects_promotion_even_with_recomputed_hashes(self):
        for key, value in (("physical_switch", "passed"), ("qualification", "eligible")):
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, f"mismatch: {key}"):
                self.check(archive({key: value}))

    def test_archive_budget_is_checked_before_parsing(self):
        with self.assertRaisesRegex(ValueError, "ZIP limit"):
            self.check(b"x" * (candidate.ARCHIVE_LIMIT + 1))
