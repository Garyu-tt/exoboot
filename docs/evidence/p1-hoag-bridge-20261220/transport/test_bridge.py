"""Pass the two public source roots just as for check_bridge.py."""
import sys
import unittest
from pathlib import Path

import check_bridge as cb


class BridgeTests(unittest.TestCase):
    def test_reference(self):
        report = cb.audit(S, E)
        self.assertEqual(len(report['g09_diagnostic']['mmio_cmdline']), 2)
        self.assertEqual(len(report['s36_proposed']['mmio_cmdline']), 4)

    def test_device_window(self):
        def altered(name):
            return (S/name).read_text(encoding='utf-8').replace('SKR_VIRTIO_MMIO_BYTES 0x200u',
                                                              'SKR_VIRTIO_MMIO_BYTES 0x1000u')
        with self.assertRaisesRegex(ValueError, 'mapped window'):
            cb.endpoints(altered)

    def test_irq_mismatch(self):
        def altered(name):
            return (S/name).read_text(encoding='utf-8').replace('REPLAY_GPU_IRQ 9u', 'REPLAY_GPU_IRQ 7u')
        with self.assertRaisesRegex(ValueError, 'GPU routing'):
            cb.endpoints(altered)

    def test_queue_mismatch(self):
        def altered(name):
            return (S/name).read_text(encoding='utf-8').replace('device_id = 18, .queue_count = 2',
                                                              'device_id = 18, .queue_count = 1')
        with self.assertRaisesRegex(ValueError, 'INPUT0 endpoint'):
            cb.endpoints(altered)

    def test_mixed_profiles(self):
        ev = E/'docs/evidence'
        g = cb.launch_args((ev/'p1-g09-native17-physical-20261220/launch_stock_gpu_g09.sh').read_bytes())
        t = cb.stock_args((ev/'p1-stock-installed1280-candidate-20261220/candidate.py').read_bytes(),
                          (ev/'p1-guest-3d-interval-20261220/check_submits.py').read_bytes())
        for name, args in [('G09', t), ('S36', g), ('G09', g + ['--net-user']),
                           ('S36', [a for a in t if not a.startswith('--disk-cow')])]:
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, 'argv'):
                cb.vector(name, args, {})


if __name__ == '__main__':
    S, E = map(Path, sys.argv[1:])
    unittest.main(argv=[sys.argv[0]])
