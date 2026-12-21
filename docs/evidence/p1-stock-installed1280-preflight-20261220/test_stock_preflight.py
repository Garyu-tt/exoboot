"""Use only public summaries, two reviewed awk predicates and synthetic stdin."""
import json
from pathlib import Path
import re
import subprocess
import unittest

import stock_preflight as sp


ROOT = Path(__file__).resolve().parents[3]


def meminfo(free):
    return (f'MemFree: {free + 515072} kB\nCmaFree: 515072 kB\nSwapTotal: 0 kB\n'
            'Cached: 1500032 kB\nMemAvailable: 3310000 kB\n')


def old_gate(guest):
    options = ['phase=poststage', 'base_bytes=682305938', 'base_resident_bytes=682307584',
               f'guest_mib={guest}', 'cow_cap_mib=128', 'backend_mib=8',
               'startup_runtime_bytes=293601280', 'steady_runtime_bytes=25165824',
               'gpu_shadow_mib=256', 'host_reserve_mib=136']
    cmd = ['awk'] + [s for opt in options for s in ('-v', opt)] + ['-f', str(ROOT/sp.OLD_GATE)]
    p = subprocess.run(cmd, input=meminfo(2172100), capture_output=True, text=True, timeout=5)
    return p.returncode, json.loads(p.stdout)


class Preflight(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.report = sp.report(ROOT)

    def test_s35_unchanged(self):
        status, out = old_gate(1536)
        self.assertEqual((status, out['remaining_unreserved_bytes']), (0, 34803712))
        self.assertEqual(out['general_free_bytes'], 2224230400)

    def test_profile16_rejects_installed(self):
        status, out = old_gate(1280)
        self.assertEqual((status, out['reason']), (2, 'unsupported_profile16_guest_mib'))

    def test_reference_boundaries(self):
        # Isolate reviewed pure awk, never invoke the shell or a physical path.
        src = (ROOT/sp.G06/'launch_stock_gpu_g06.sh').read_text()
        awk = re.search(r'''capacity\(\) \{.*?"\$B" awk '(.*?)' "\$1"''', src, re.S)[1]
        for phase, floor, transfers in [('prestage', 1941504, [668536]), ('poststage', 1908736, [])]:
            for gap in (-4, 0, 4):
                free = floor + gap
                result = sp.compare_saved(phase, free+515072, 515072, 0, base_blocks=1332632,
                                          transfer_files=transfers)
                # The reference G06 check lacks both new COW and transfer reserve.
                charged = 128*1024 + (32768 if phase == 'prestage' else 0)
                ref = subprocess.run(['awk', awk], input=meminfo(free-charged),
                                     capture_output=True, text=True, timeout=5)
                self.assertEqual(ref.returncode, 3 if gap < 0 else 0)
                self.assertIn(f'margin_KiB={gap}\n', ref.stdout)
                self.assertEqual(result['margin_kib'], gap)
                self.assertEqual(result['capacity_only'], ref.returncode == 0)
                self.assertFalse(result['launch_authorized'])

    def test_reject_invalid_measurements(self):
        valid = dict(phase='poststage', memfree=2500000, cmafree=515072, swap=0, base_blocks=1332632)
        for obj in [dict(swap=4), dict(swap=False), dict(memfree=None), dict(memfree=2500001),
                    dict(cmafree=2500004), dict(cmafree=-4), dict(base_blocks=1332631),
                    dict(base_blocks=1332633), dict(memfree=5000000), dict(phase='prestage'),
                    dict(phase='launch'), dict(transfer_files=[4]), dict(phase='prestage', transfer_files=[True])]:
            with self.subTest(obj=obj), self.assertRaises(ValueError):
                sp.compare_saved(**(valid | obj))

    def test_separate_pages_and_controls(self):
        self.assertEqual(sp.pages_kib(sp.INITRD), 37884)
        self.assertEqual(sp.pages_kib(sp.KERNEL), 14776)
        self.assertEqual(sp.pages_kib(668536), 656)
        at_cap = [28*sp.MIB - 4096, 1]
        self.assertTrue(sp.compare_saved('prestage', 2500000, 515072, 0,
                                        base_blocks=1332632, transfer_files=at_cap)['capacity_only'])
        with self.assertRaises(ValueError):
            sp.compare_saved('prestage', 2500000, 515072, 0, base_blocks=1332632, transfer_files=at_cap+[1])

    def test_history(self):
        self.assertEqual(list(self.report['historical_general_free_kib'].values()),
                         [2172100, 2167700, 2051088, 2045792, 2033096, 2027988, 2023256, 2022556])
        self.assertEqual(self.report['net_decline_since_S35_final_kib'], 149544)
        self.assertEqual(self.report['G06_selected_page_rounded_kib'], 1308)
        self.assertIsNone(self.report['post_G06_free_kib'])
        self.assertFalse(self.report['launch_authorized'] or self.report['physical_bound_proved'])

    def test_sensitivity(self):
        cases = self.report['scenarios']
        self.assertEqual(cases['historical_before_G06_execution']['poststage_margin_kib'], 113820)
        self.assertEqual(cases['assumed_G06_24MiB']['prestage_margin_kib'], 56476)
        self.assertEqual(cases['assumed_G06_24MiB_plus_both_boot_copies']['prestage_margin_kib'], 3816)
        self.assertEqual(cases['additional_compressed_base']['poststage_margin_kib'], -552496)
        self.assertEqual(cases['additional_full_sg_and_command']['poststage_margin_kib'], -150452)

    def test_disk(self):
        d = sp.cow_geometry()
        self.assertEqual((d['cow_cap'], d['cow_file_bytes'], d['slots']), (134217728, 134164480, 2041))
        self.assertEqual(d['data_offset'] + d['slots']*65536, d['cow_file_bytes'])
        self.assertEqual(d['header_and_first_snapshot_pages'], 204800)
        self.assertEqual(d['cow_cap'] - d['cow_file_bytes'], 52 * 1024)

    def test_mismatched_pin_fails(self):
        with self.assertRaises(ValueError):
            sp.checked(ROOT, sp.OLD_GATE, '0'*64)


if __name__ == '__main__':
    unittest.main()
