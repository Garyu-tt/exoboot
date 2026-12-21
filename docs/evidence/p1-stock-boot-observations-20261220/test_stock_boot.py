"""Synthetic boots and SHA-pinned, published Exoboot controls only."""
import contextlib
import importlib.util
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

import check_stock_boot as b


def row(body, pid1=False):
    return ('[    1.100000] '+('systemd[1]: ' if pid1 else '')+body+'\r\n').encode()


def ok(body):
    return ('[\x1b[0;32m  OK  \x1b[0m] '+body+'\r\r\n').encode()


LINUX = row('Linux version 6.8.0-151-generic test')
COMMAND = row('Kernel command line: '+' '.join(b.DEVICES)+' '+b.COMMAND)
MMIO = b''.join(row(f'virtio-mmio: Registering device virtio-mmio.{n} at 0x{lo}-0x{hi}, IRQ {irq}.')
                for n, (_, lo, hi, irq) in enumerate(b.SLOTS.values()))
ROOT = row('EXT4-fs (vda): mounted filesystem '+b.ROOT+' ro with ordered data mode. Quota mode: none.')
RW = row('EXT4-fs (vda): re-mounted '+b.ROOT+' r/w.')
EARLY = (LINUX+COMMAND+MMIO+
         row('virtio_blk virtio0: [vda] 6291456 512-byte logical blocks (3.22 GB/3.00 GiB)')+
         row('Run /init as init process')+ROOT+b'Begin: Running /scripts/init-bottom ... done.\r\n')
MAIN = (row('systemd 255.4-1ubuntu8.19 running in system mode (test)', True)+
        row('Detected architecture x86-64.', True)+b'Welcome to Ubuntu 24.04.5 LTS!\n')
TRIGGER = ok('Finished systemd-udev-trigger.service - Coldplug All udev Devices.')
UDEVD = ok('Started systemd-udevd.service - Rule-based Manager for Device Events and Files.')
DRM = row('[drm] Initialized virtio_gpu 0.1.0 0 for virtio-mmio.2 on minor 0')
INPUT = row('input: TEST as /devices/virtio-mmio-cmdline/virtio-mmio.3/virtio3/input/input5')
PAD = row('input: TEST as /devices/virtio-mmio-cmdline/virtio-mmio.4/virtio4/input/input6')
LOGIN = ok('Started systemd-logind.service - User Login Management.')
SDDM = ok('Started sddm.service - Simple Desktop Display Manager.')
USER = row('Started user@1000.service - User Manager for UID 1000.', True)
TARGET = ok('Reached target graphical.target - Graphical Interface.')
BOOT = EARLY+MAIN+RW+DRM+TRIGGER+UDEVD+INPUT+PAD+LOGIN+SDDM+TARGET+USER
CMD36 = row('Kernel command line: '+b.COMMANDS['S36'])
MMIO36 = (row('virtio-mmio: Registering device virtio-mmio.0 at 0xf0000000-0xf00001ff, IRQ 5.')+
          row('virtio-mmio: Registering device virtio-mmio.1 at 0xf0003000-0xf00031ff, IRQ 9.')+
          row('virtio-mmio: Registering device virtio-mmio.2 at 0xf0004000-0xf0004fff, IRQ 10.')+
          row('virtio-mmio: Registering device virtio-mmio.3 at 0xf0005000-0xf0005fff, IRQ 11.'))
BOOT36 = (BOOT.replace(COMMAND+MMIO, CMD36+MMIO36).replace(b'.2 on minor', b'.1 on minor')
          .replace(b'.3/virtio3/', b'.2/virtio2/').replace(b'.4/virtio4/', b'.3/virtio3/'))


class Synthetic(unittest.TestCase):
    def test_s36_no_network(self):
        d = b.scan(BOOT36, 'S36')
        self.assertEqual(d['comparison'],
                         dict(reference='S36', exact_command='S36', command_matches=True,
                              registration_sequence_matches=True, missing_mmio=[],
                              expected_mmio=['block','gpu','touch','gamepad'],
                              registered_mmio=['block','gpu','touch','gamepad']))
        self.assertEqual(d['deviations'], {})
        self.assertEqual(d['unobserved'], [])
        self.assertFalse(any(d[k] for k in b.LIMITS))
        for key in ('tty0_option', 'fbcon_option', 'module_option', 's36_command_exact'):
            self.assertIn(key, d['observed'])
        self.assertNotIn('s35_command_family', d['observed'])
        self.assertNotIn('mmio_network', d['observed'])
        d = b.scan(LINUX+CMD36, 'S36')
        self.assertEqual(d['comparison']['missing_mmio'], ['block','gpu','touch','gamepad'])
        self.assertFalse(d['comparison']['registration_sequence_matches'])

    def test_no_plan_substitution(self):
        for raw, plan, actual in ((BOOT, 'S36', 'S35'), (BOOT36, 'S35', 'S36')):
            d = b.scan(raw, plan)
            self.assertEqual(d['comparison']['exact_command'], actual)
            self.assertFalse(d['comparison']['command_matches'])
            self.assertFalse(d['comparison']['registration_sequence_matches'])
            self.assertIn('command_plan_mismatch', d['deviations'])
        for option in (b'console=tty0 ', b' fbcon=nodefer', b' modules_load=virtio_gpu,virtio_input',
                       b'virtio_mmio.device=512@0xf0003000:9 '):
            d = b.scan(BOOT36.replace(option, b''), 'S36')
            self.assertIsNone(d['comparison']['exact_command'])
            self.assertTrue(d['comparison']['registration_sequence_matches'])
            self.assertIn('command_plan_mismatch', d['deviations'])

    def test_s36_slot_errors(self):
        regs = MMIO36.splitlines(keepends=True)
        # A missing line, incorrect IRQ, reordered transport or extra device
        # must all be observable even with the exact command line.
        bad = (b''.join(regs[:3]), MMIO36.replace(b'IRQ 10.', b'IRQ 7.'),
               MMIO36.replace(b'0xf00031ff', b'0xf0003fff'),
               MMIO36.replace(b'mmio.1 at', b'mmio.5 at'),
               regs[0]+regs[2]+regs[1]+regs[3],
               MMIO36+row('virtio-mmio: Registering device virtio-mmio.4 at 0xf0002000-0xf00021ff, IRQ 7.'),
               MMIO36+row('virtio-mmio: Registering device ?'))
        for regs in bad:
            d = b.scan(BOOT36.replace(MMIO36, regs), 'S36')
            self.assertTrue(d['comparison']['command_matches'])
            self.assertFalse(d['comparison']['registration_sequence_matches'])
        d = b.scan(BOOT36.replace(MMIO36, bad[1]), 'S36')
        self.assertEqual(d['comparison']['missing_mmio'], ['touch'])
        self.assertIn('touch_slot_input', d['unobserved'])
        d = b.scan(BOOT36.replace(MMIO36, bad[5]), 'S36')
        self.assertIn('unexpected_mmio_network', d['deviations'])

    def test_partial_order(self):
        for run in (BOOT, BOOT.replace(DRM+TRIGGER, TRIGGER+DRM),
                    BOOT.replace(TARGET+USER, USER+TARGET)):
            d = b.scan(run)
            self.assertEqual(d['deviations'], {})
            self.assertEqual(d['unobserved'], [])
            self.assertEqual(d['ordered_core'], list(b.CORE))
            self.assertFalse(any(d[k] for k in b.LIMITS))

    def test_options_are_requests_only(self):
        special = COMMAND.replace(b'console=ttyS0', b'console=tty0 console=ttyS0')
        special = special[:-2]+b' fbcon=nodefer modules_load=virtio_gpu,virtio_input\r\n'
        d = b.scan(LINUX+special+MMIO)
        for key in ('s35_command_family', 'module_option', 'tty0_option', 'fbcon_option'):
            self.assertIn(key, d['observed'])
        for key in ('virtio_gpu_initialized', 'touch_slot_input', 'gamepad_slot_input',
                    'coldplug_trigger_finished', 'user_1000_manager_started'):
            self.assertIn(key, d['unobserved'])
        for command in (special.replace(b'console=tty0 ', b''),
                        special.replace(b'ro rootwait', b'rw rootwait'),
                        special.replace(b'rootwait', b'rootwait init=/example'),
                        COMMAND.replace(b'target', b'target systemd.unit=rescue.target')):
            with self.subTest():
                d = b.scan(LINUX+command)
                self.assertIn('command_differs_from_s35_family', d['deviations'])
                self.assertNotIn('s35_command_family', d['observed'])

    def test_missing_and_failed_unit(self):
        partial = (EARLY+MAIN+row('Starting systemd-udev-trigger.service - Coldplug All udev Devices...', True)+
                   row('Queued start job for default target graphical.target.', True)+
                   ok('Finished modprobe@drm.service - Load Kernel Module drm.')+
                   b'[FAILED] Failed to start sddm.service - Simple Desktop Display Manager.\r\n')
        d = b.scan(partial)
        for key in ('graphical_target', 'coldplug_trigger_finished', 'sddm_started', 'gpu_slot_drm'):
            self.assertIn(key, d['unobserved'])
        self.assertIn('drm_modprobe_finished', d['observed'])
        self.assertIn('failed_unit_sddm.service', d['deviations'])
        d = b.scan(BOOT+row('sddm.service: Failed with result exit-code.', True))
        self.assertIn('failed_or_stopped_unit_sddm.service', d['deviations'])

    def test_optional_module_diagnostic_and_drm_error(self):
        diag = row("systemd-modules-load[150]: Inserted module 'virtio_input'")
        error = row('[drm:virtio_gpu_dequeue_ctrl_func [virtio_gpu]] *ERROR* response example')
        d = b.scan(EARLY+MAIN+diag+error)
        self.assertIn('virtio_input_insert_notice', d['observed'])
        self.assertIn('touch_slot_input', d['unobserved'])
        self.assertIn('gamepad_slot_input', d['unobserved'])
        self.assertIn('drm_error', d['deviations'])
        self.assertIn('virtio_gpu_initialized', d['unobserved'])

    def test_transport_mapping_requires_observed_slot(self):
        d = b.scan(BOOT.replace(b'IRQ 10.', b'IRQ 12.').replace(DRM, DRM.replace(b'.2 on', b'.3 on')))
        self.assertIn('touch_slot_input', d['unobserved'])
        self.assertIn('gpu_slot_drm', d['unobserved'])
        self.assertIn('virtio_gpu_initialized', d['observed'])
        self.assertIn('gamepad_slot_input', d['observed'])
        self.assertIn('input_transport_unmatched', d['deviations'])
        self.assertIn('drm_transport_unmatched', d['deviations'])
        d = b.scan(BOOT.replace(INPUT, INPUT.replace(b'/virtio3/', b'/usb/')))
        self.assertIn('touch_slot_input', d['unobserved'])

    def test_no_inference_from_echo_or_wrong_identity(self):
        rows = (b'echo '+SDDM+USER.replace(b'systemd[1]', b'systemd[7]')+
                USER.replace(b'UID 1000', b'UID 2000')+
                SDDM.replace(b'Simple Desktop', b'Foreign')+b'echo '+DRM+
                LOGIN.replace(b'\x1b[0;32m', b'\x1b[2J')+TRIGGER[:-1])
        d = b.scan(EARLY+MAIN+rows)
        for key in ('logind_started', 'sddm_started', 'user_1000_manager_started',
                    'coldplug_trigger_finished', 'virtio_gpu_initialized'):
            self.assertIn(key, d['unobserved'])
        self.assertGreater(d['partial_tail_bytes'], 0)
        self.assertGreater(d['skipped_control_rows'], 0)

    def test_incomplete_or_reordered_core(self):
        d = b.scan(BOOT.replace(ROOT, ROOT.replace(b'000000000002', b'000000000003')))
        self.assertIn('unexpected_root_mount', d['deviations'])
        self.assertIn('root_ro', d['unobserved'])
        self.assertEqual(d['ordered_core'][-1], 'run_init')
        d = b.scan(BOOT.replace(EARLY+MAIN, LINUX+MAIN+EARLY[len(LINUX):])
                   .replace(LOGIN+SDDM, SDDM+LOGIN))
        self.assertIn('order_logind_started_before_sddm_started', d['deviations'])
        self.assertIn('order_root_ro_before_main_systemd_255', d['deviations'])
        self.assertNotEqual(d['ordered_core'], list(b.CORE))

    def test_login_or_panic_is_boundary(self):
        for boundary in (b'test login: auto\r\n', b'p1@unit:~$ test\r\n', b'(initramfs) \r\n',
                         row('Kernel panic - not syncing: error')):
            d = b.scan(EARLY+MAIN+boundary+SDDM+LOGIN+USER)
            self.assertIsNotNone(d['stop_line'])
            self.assertTrue({'sddm_started','logind_started','user_1000_manager_started'}
                            .issubset(d['unobserved']))

    def test_no_guest_text_in_report(self):
        private = b'EXAMPLE_NEVER_EMIT'
        d = b.scan(BOOT.replace(b'TEST', private)+private+b'\n')
        self.assertNotIn(private.decode(), json.dumps(d))

    def test_inconsistent_prefix(self):
        for data in (b'', b'no boot\n', BOOT+LINUX, BOOT+COMMAND, BOOT+MMIO,
                     BOOT+b'A'*16385+b'\n', BOOT.replace(b'6.8.0-151', b'6.8.0-152')):
            with self.assertRaises(ValueError):
                b.scan(data)

    def test_external_prefix_pin_and_safe_cli(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/'unit.bin'
            path.write_bytes(EARLY+MAIN+b'private tail\n')
            self.assertEqual(b.read_prefix(path, len(EARLY), b.digest(EARLY)), EARLY)
            for size, pin in ((len(EARLY)+1,b.digest(EARLY)), (len(BOOT), b.digest(BOOT)),
                              (0,b.digest(EARLY)), (len(EARLY),'0'*64)):
                with self.assertRaises(ValueError):
                    b.read_prefix(path, size, pin)
            args = ['check', 'prefix', str(path), '--plan', 'S36',
                    '--bytes', str(len(EARLY)), '--sha256', '0'*64]
            out = io.StringIO()
            with patch.object(sys, 'argv', args), contextlib.redirect_stdout(out):
                self.assertEqual(b.main(), 2)
            self.assertEqual(json.loads(out.getvalue()), dict(prefix_checked=False))


class Published(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        here = Path(__file__).resolve().parent
        root = here.parent
        cls.root = root
        cls.data = b.historical(root)

    def test_s36_command_from_candidate(self):
        path = self.root/'p1-stock-installed1280-candidate-20261220'/'candidate.py'
        spec = importlib.util.spec_from_file_location('offline_candidate', path)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        args = module.profile()
        info = module.target(b''.join(a.encode('ascii')+b'\0' for a in args))
        self.assertEqual(info['sha256'], 'fdbb834aa9efd8de741ffcfb0e60666f1116df6a17f2857148ea6fd03f0a8814')
        self.assertFalse(info['network'])
        self.assertEqual(args[-1], '--cmdline='+b.S36_COMMAND)
        self.assertEqual(b.COMMANDS['S36'].split(' console=tty0 ')[0],
                         'virtio_mmio.device=512@0xf0000000:5 virtio_mmio.device=512@0xf0003000:9 '
                         'virtio_mmio.device=4K@0xf0004000:10 virtio_mmio.device=4K@0xf0005000:11')

    def test_published_summary(self):
        stored = Path(__file__).with_name('historical.json')
        self.assertEqual(json.loads(stored.read_bytes()),
                         dict(schema=b.SCHEMA, records=self.data))

    def test_s34_s35(self):
        d = self.data['S35']
        self.assertEqual(d['comparison']['exact_command'], 'S35')
        self.assertTrue(d['comparison']['registration_sequence_matches'])
        self.assertEqual(len(d['comparison']['registered_mmio']), 5)
        self.assertEqual(d['ordered_core'], list(b.CORE))
        self.assertEqual(d['deviations'], {})
        self.assertEqual(d['observed']['transient_machine_id']['first'], 400)
        self.assertEqual(d['observed']['mmio_touch']['first'], 201)
        self.assertTrue(set(b.LATER).issubset(d['unobserved']))
        d = self.data['S34']
        self.assertEqual(d['ordered_core'][-1], 'init_bottom_done')
        self.assertEqual(d['observed']['autofs4_message']['first'], 398)
        self.assertIn('main_systemd_255', d['unobserved'])

    def test_qemu_comparators(self):
        d = self.data['QEMU03_before_input']
        self.assertEqual(d['stop_line'], 517)
        for key, n in [('drm_modprobe_finished',425), ('root_rw',436), ('coldplug_trigger_finished',438),
                       ('udevd_started',467), ('logind_started',503), ('sddm_started',507),
                       ('graphical_target',511)]:
            self.assertEqual(d['observed'][key]['first'], n)
        self.assertTrue({'virtio_gpu_initialized','user_1000_manager_started','touch_slot_input'}
                        .issubset(d['unobserved']))
        other = self.data['QEMU_multi_user_prefix']
        self.assertIn('multi_user_target', other['observed'])
        self.assertIn('sddm_started', other['unobserved'])

    def test_diagnostic_and_panic(self):
        d = self.data['S30_diagnostic_prefix']
        self.assertEqual(d['observed']['gpu_slot_drm']['first'], 388)
        self.assertEqual(d['observed']['virtio_gpu_fb']['first'], 390)
        self.assertIn('main_systemd_255', d['unobserved'])
        self.assertEqual(self.data['S31_panic']['deviations']['panic'], 383)


if __name__ == '__main__':
    unittest.main()
