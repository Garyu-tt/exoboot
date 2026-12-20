import json
from pathlib import Path
import subprocess
import unittest

import phase_memory as p


ROOT = Path(__file__).resolve().parents[4]


class Analysis(unittest.TestCase):
    def test_signatures_and_recorded_numbers(self):
        report = p.report(ROOT)
        self.assertGreaterEqual(len(report['source_checks']), 15)
        self.assertEqual(report['original_g04'], dict(required_kib=2023424, margin_kib=9672))
        self.assertFalse(report['physical_bound_proved'])
        self.assertFalse(report['launch_authorized'])

    def test_old_margin_and_expanded_staging(self):
        self.assertEqual(sum(p.INPUTS), 120614296)
        self.assertEqual(p.SLACK, 13603432)
        self.assertEqual(p.DECODER + p.CORE + p.SLACK + sum(p.INPUTS), p.STARTUP)
        self.assertEqual(p.INPUT_SPAN, 120631296)
        self.assertEqual((p.STAGE, p.STAGING_MAP), (56*p.MiB, 58*p.MiB))
        self.assertEqual(p.BANK_PADDING, 6*p.MiB)

    def test_disk_including_full_cow(self):
        disk = p.image_layout()
        self.assertEqual(disk['base_page_bytes'], 682307584)
        self.assertEqual(disk['header_and_first_snapshot_pages'], 204800)
        self.assertEqual(disk['cow_file_bytes'], 134164480)
        self.assertEqual(disk['slots'], 2041)
        self.assertEqual(p.phases(96)['disk_attach'] - p.phases(96)['install'],
                         p.COW - p.STAGING_MAP)
        self.assertEqual(p.COW, 134217728)

    def test_phase_peaks_and_prestage(self):
        for b, peak, margin in [(96, 2029588, 3508), (128, 2031696, 1400), (256, 2162768, -129672)]:
            s = p.scenario(b)
            plan = s['conditional_inclusive_backing']
            self.assertEqual(plan['required_kib'], peak)
            self.assertEqual(plan['margin_kib'], margin)
            self.assertLess(plan['prestage_margin_kib'], 0)
            self.assertEqual(plan['prestage_margin_kib'], margin-32768)
            for name in set(s) - {'conditional_inclusive_backing'}:
                self.assertLess(s[name]['margin_kib'], 0)

    def test_missing_residency_and_page_boundaries(self):
        for b in (96,128):
            name = 'conditional_inclusive_backing'
            n = p.scenario(b)[name]['margin_kib']
            self.assertEqual(p.scenario(b, n*p.KiB)[name]['margin_kib'], 0)
            self.assertEqual(p.scenario(b, n*p.KiB+1)[name]['margin_kib'], -4)
            self.assertLess(p.scenario(b, p.INITRD)[name]['margin_kib'], 0)
        with self.assertRaises(ValueError):
            p.scenario(128, -1)
        with self.assertRaises(ValueError):
            p.scenario(64)

    def test_separate_minimum_payload_and_entries(self):
        self.assertEqual(p.REQUEST, 2128*p.KiB)
        self.assertEqual(p.DEFAULT_ENTRIES, 256*p.MiB)
        self.assertEqual(p.phases(96, stock_entry_arrays=True)['execution'] -
                         p.phases(96)['execution'], 256*p.MiB)

    def test_unmodified_awkv1_on_synthetic_meminfo(self):
        # Unit input only. These values reproduce a difference, not a physical read.
        gate = ROOT/'exoboot/tools/p1/native-memory-admission.awk'
        values = dict(phase='poststage', base_bytes=682305938, base_resident_bytes=682307584,
                      guest_mib=1536, cow_cap_mib=128, backend_mib=8, startup_runtime_bytes=293601280,
                      steady_runtime_bytes=25165824, host_reserve_mib=152)
        mem = 'MemFree: 2548168 kB\nCmaFree: 515072 kB\nSwapTotal: 0 kB\nCached: 999999 kB\n'
        for b in (96,128,256):
            args = ['awk', '-v', 'gpu_shadow_mib='+str(b)]
            for k, v in values.items():
                args += ['-v', f'{k}={v}']
            out = subprocess.run(args + ['-f', str(gate)], input=mem, text=True, capture_output=True)
            self.assertEqual(out.returncode, 3)
            gate_report = json.loads(out.stdout)
            self.assertEqual(gate_report['general_free_bytes'], p.GENERAL)
            self.assertEqual(gate_report['peak_additional_required_bytes'], 2104*p.MiB)
            self.assertEqual(gate_report['remaining_unreserved_bytes'], -121400*p.KiB)
            self.assertEqual(gate_report['cached_or_mem_available_credit_bytes'], 0)


if __name__ == '__main__':
    unittest.main()
