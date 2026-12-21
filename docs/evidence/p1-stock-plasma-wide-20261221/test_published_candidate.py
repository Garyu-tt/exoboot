"""Exercise the actual candidate admission separately from synthetic sessions."""
import unittest
from unittest.mock import patch

import check_wide_interval as c
import check_wide_prefix as p

RUNNER = '4f1531806a04e0a2cd56dfad93d109201e3395766741d12e496f16ca097ea057'
REPORT = 'ca78d066e0e8cd732dcb817983e09a177f2486f944a482da7c7a235b3e84f220'


class Candidate(unittest.TestCase):
    def test_published_candidate_is_the_only_reference(self):
        for reader in (c, p.reader(p.HERE)):
            self.assertEqual(reader.w.BINARY_SHA, RUNNER)
            self.assertEqual(reader.candidate(reader.ROOT, RUNNER, 0),
                             dict(candidate='native18', candidate_report_sha256=REPORT))

    def test_reject_reference_and_prior_executable(self):
        for other in (c.REFERENCE, '1c6348d5547b4b0415cd146e0f88a628af53f9f1fa90b9b27fbf9a10a2589618',
                      None, c.S36, REPORT):
            with self.subTest(binary=other), self.assertRaises(ValueError):
                c.candidate(c.ROOT, other, 0)

    def test_backing_is_a_separate_abi(self):
        for other in (False, 1, 2, '0', None):
            with self.subTest(backing=other), self.assertRaises(ValueError):
                c.candidate(c.ROOT, RUNNER, other)

    def test_changed_digest_or_swapped_receipt(self):
        with patch.object(c, 'REPORT_SHA', c.S36), self.assertRaises(ValueError):
            c.candidate(c.ROOT, RUNNER, 0)
        with patch.object(c, 'REPORT', c.REPORT.replace('/report.json','/left.json')), self.assertRaises(ValueError):
            c.candidate(c.ROOT, RUNNER, 0)
