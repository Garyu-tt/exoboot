"""Synthetic installed-1280 interval tests. No launch, input device or archive reads."""
from copy import deepcopy
import io
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

import check_submits as c
import test_submits as t
import test_backing as backing
import test_sg_quota as quota


KERNEL = '/run/p0/p1-a6a743/s30/vmlinuz-6.8.0-151-generic'
INITRD = '/run/p0/p1-stock-amd64v1-s32-01/initrd.img'
BASE = '/run/p0/p1-proshka-s31-01/base/ubuntu-desktop.skrz'
COW = '/fixture/cow/tmpfs/root.cow'
NET = ('net-user libslirp=4.8.0 mac=02:53:4b:52:00:02 subnet=10.0.2.0/24 dhcp=10.0.2.15 '
       'dns=10.0.2.3 virtio_mmio.device=512@0xf0002000:7')
S35 = ('console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 '
       'root=UUID=8f40a6a7-43c6-40df-8fe1-000000000002 ro rootwait '
       'systemd.unit=graphical.target nolapic noapic acpi=off hpet=disable')
VT = 'console=tty0 ' + S35 + ' fbcon=nodefer modules_load=virtio_gpu,virtio_input'
BUDGET = {'extended': (8000000000, 1100000, 4000000), 'graphics': (12000000000, 1650000, 8000000)}
G06 = 'ca2745b1bc8d5ed2547d7debea482cfcaa58040c14c1386a5e1b752652b9d1b5'
G05 = '1d906174bac7042dd616eb97834154f24b29b6a5564f5a307e214c81fab90cde'


def args(policy='graphics', command=S35, devices=(3, 6), net=True):
    limit, calls, step = BUDGET[policy]
    words = ['/run/p0/p1-a6a743/egl/lib/ld-linux-aarch64.so.1', '--inhibit-cache', '--library-path',
             '/fixture/runtime/lib:/run/p0/p1-a6a743/virgl/lib:/run/p0/p1-a6a743/egl/lib',
             '/fixture/runtime/bin/linux_direct16', KERNEL, INITRD, '1280', str(limit), 'native',
             '--'+policy+'-boot-budget', '--max-calls='+str(calls), '--progress='+str(step),
             '--installed1280', '--serial-stdin', '--rtc-host', '--native-kernel-zstd', '--rng-seed-host',
             '--runtime-stats', '--code-fingerprint']
    if net:
        words.append('--net-user')
    words += ['--disk-zstd='+BASE, '--disk-cow='+COW, '--disk-cow-limit-mib=128',
              '--gpu-virgl=gl', '--gpu-output=720x1280:90']
    for device in devices:
        words += ['--input-evdev', '/dev/input/event'+str(device)]
    return words + ['--cmdline='+command]


def encode(words):
    return ('\0'.join(words)+'\0').encode()


def header(policy='graphics', devices=(3, 6), net=True):
    limit, calls, _ = BUDGET[policy]
    rows = [c.PROBE, f'{policy}-boot-budget retired-limit={limit} call-limit={calls} '
            f'requested={limit} max-calls={calls}', *c.INSTALLED_KERNEL,
            'rtc-host utc=2026-01-01T00:00:00Z unix=1767225600', *c.INSTALLED_DISK]
    if net:
        rows.append(NET)
    rest = t.startup().decode().splitlines()
    rows += rest[rest.index(c.OPEN):-2]
    for i, device in enumerate(devices):
        path = '/dev/input/event'+str(device)
        info = dict(event='input_native_capabilities', index=i, path_hex=path.encode().hex(),
                    name_hex='01', serial_hex='', bustype=1, vendor=2, product=3, version=4,
                    properties='', events={'1':'03'}, abs=[])
        rows += [json.dumps(info), f'input-evdev index={i} device-id=18 mmio=f000{4+i}000 irq={10+i}']
    rows += rest[-2:]
    return ('\n'.join(rows)+'\n').encode()


def group(n, mode=0, policy='graphics'):
    retired = BUDGET[policy][2] * n
    suffix = [b'', backing.row(n, retired=retired), quota.row(n, retired=retired)][mode]
    return t.sample(n, retired=retired) + suffix


def bundle(argv=None, start=None, policy='graphics', mode=0, binary=t.BIN, tail=None, first=None):
    raw = encode(args(policy)) if argv is None else argv
    if first is None:
        first = group(1, mode, policy)
    first = (header(policy) if start is None else start) + first
    if tail is None:
        tail = b''.join(group(n, mode, policy) for n in range(2, 6))
    meta, log = t.bundle(first, tail)
    meta['schema'] = 'p1-submit-installed1280-v1'
    meta['installed_inputs'] = {
        k: dict(path=p, bytes=c.STOCK[k][0], sha256=c.STOCK[k][1])
        for k, p in [('kernel', KERNEL), ('initrd', INITRD), ('base', BASE)]}
    meta['identity'].update(binary_sha256=binary, argv_nul_sha256=c.sha(raw))
    for label in ('left', 'right'):
        for when in ('before', 'after'):
            meta[label][when]['identity'] = deepcopy(meta['identity'])
    return meta, binary, raw, log


class Installed(unittest.TestCase):
    def test_selectors_and_controls(self):
        for policy in ('extended', 'graphics'):
            for mode in (0, 1, 2):
                for devices, net, cmd in [((3, 6), True, S35), ((3,), False, VT), ((), False, S35)]:
                    with self.subTest(policy=policy, mode=mode, devices=devices):
                        case = bundle(encode(args(policy, cmd, devices, net)), header(policy, devices, net),
                                      policy=policy, mode=mode)
                        report = c.inspect(*case, t.PLASMA, backing=mode == 1, backing_v2=mode == 2)
                        self.assertEqual(report['schema'], 'p1-submit-installed1280-analysis-v1')
                        self.assertEqual(report['pair']['delta']['nonempty'], 4)
                        self.assertTrue(report['recorded_stock_input_seals_match'])
                        self.assertFalse(report['input_files_read_by_checker'])
                        self.assertFalse(report['cow_freshness_verified'])
                        self.assertFalse(report['stock_desktop_boot_proved'])
                        self.assertNotIn('/run/', json.dumps(report))
                        for key in c.NO_CLAIMS:
                            self.assertIs(report[key], False)

    def test_profile16_unchanged(self):
        meta, log = t.bundle()
        result = c.inspect(meta, t.BIN, t.ARGV, log)
        self.assertEqual(result['schema'], 'p1-submit-analysis-v1')
        self.assertNotIn('layout', result)
        self.assertNotIn('recorded_stock_input_seals_match', result)
        for start in (header(), t.startup().replace(b'profile=16 ram-mib=1536 kernel=111 initrd=22',
                                                  c.INSTALLED_KERNEL[3].encode()),
                      t.startup().replace(b'overlay-cap=0', b'overlay-cap=134217728')):
            meta, log = t.bundle(start+t.sample(1))
            with self.assertRaises(ValueError):
                c.inspect(meta, t.BIN, t.ARGV, log)

    def test_schema_binding(self):
        for old in (True, False):
            if old:
                meta, log = t.bundle()
                binary, argv = t.BIN, t.ARGV
                meta.update(schema=c.INSTALLED, installed_inputs=bundle()[0]['installed_inputs'])
            else:
                meta, binary, argv, log = bundle()
                meta.update(schema='p1-submit-interval-v1')
                del meta['installed_inputs']
            with self.assertRaises(ValueError):
                c.inspect(meta, binary, argv, log)
        for bad in (None, '', 'p1-submit-installed1280-v2', 'p1-submit-interval-v1'):
            meta, *rest = bundle()
            meta['schema'] = bad
            with self.assertRaises(ValueError):
                c.inspect(meta, *rest)

    def test_required_input_measurements(self):
        for part in ('kernel', 'initrd', 'base'):
            for key, value in (('bytes', 9015808), ('bytes', False), ('bytes', float(c.STOCK[part][0])),
                               ('sha256', c.sha(b'G02')), ('path', '/unrelated'), ('extra', 1), ('delete', None)):
                with self.subTest(part=part, field=key), self.assertRaises(ValueError):
                    meta, *rest = bundle()
                    if key == 'delete':
                        del meta['installed_inputs'][part]
                    else:
                        meta['installed_inputs'][part][key] = value
                    c.inspect(meta, *rest)
        for field in ('initrd', 'kernel', 'base'):
            meta, *rest = bundle()
            meta['installed_inputs'][field]['sha256'] = '0'*64
            with self.assertRaises(ValueError):
                c.inspect(meta, *rest)
        meta, *rest = bundle()
        del meta['installed_inputs']
        with self.assertRaises(ValueError):
            c.inspect(meta, *rest)

    def test_mixed_missing_and_false_argv(self):
        raw = encode(args())
        for old, new in [
            ('--installed1280', ''), ('--installed1280', '--profile16'), ('--installed1280', '--installed128'),
            ('--installed1280', '--installed1280=1'), ('--installed1280', '--profile16\0--installed1280'),
            ('--installed1280', '--installed1280\0--installed1280'), ('1280\0' + str(12000000000), '1536\0'+str(12000000000)),
            ('1280\0' + str(12000000000), '01280\0'+str(12000000000)), (INITRD, '-'), (INITRD, KERNEL),
            (INITRD, '/run/p0/p1-stock-gpu-g02-01/initrd.cpio'), ('--graphics-boot-budget', '--extended-boot-budget'),
            ('--graphics-boot-budget', '--graphics-boot-budget\0--extended-boot-budget'),
            ('--gpu-virgl=gl', '--gpu-software-test'), ('--gpu-output=720x1280:90', '--gpu-output=720x1280:0'),
            ('--disk-cow='+COW, '--disk-cow='+BASE), ('--disk-cow='+COW, '--disk-cow=/fixture/../other'),
            ('--disk-zstd='+BASE, '--disk-rw='+BASE), ('--disk-cow-limit-mib=128', '--disk-cow-limit-mib=256'),
            ('--disk-cow-limit-mib=128', '--disk-cow-limit-mib=0128'), ('--runtime-stats', '--runtime-stats=1'),
            ('--net-user', '--code-fingerprint'), ('/dev/input/event3', '/dev/input/event4'),
            ('systemd.unit=graphical.target', 'systemd.unit=multi-user.target'), (' ro rootwait', ' rw rootwait'),
            ('root=UUID=', 'root=LABEL='), ('console=ttyS0,115200 ', 'console=tty0 '),
            (' noapic', ' noapic rdinit=/init'), (' hpet=disable', ' hpet=disable init=/bin/sh')]:
            self.assertIn(old.encode(), raw)
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                c.inspect(*bundle(argv=raw.replace(old.encode(), new.encode(), 1)))
        for key in ('--installed1280', '--graphics-boot-budget', '--runtime-stats', '--disk-zstd='+BASE,
                    '--disk-cow='+COW, '--disk-cow-limit-mib=128', '--cmdline='+S35,
                    '--disk-cow='+COW+'\0--disk-cow-limit-mib=128', '--net-user'):
            with self.subTest(missing=key), self.assertRaises(ValueError):
                c.inspect(*bundle(argv=raw.replace(key.encode()+b'\0', b'')))
        for key in ('--profile16', '--extended-boot-budget'):
            with self.assertRaises(ValueError):
                c.arguments(t.ARGV + key.encode() + b'\0')

    def test_false_startup_and_header(self):
        start = header()
        for row in (c.PROBE, *c.INSTALLED_KERNEL, *c.INSTALLED_DISK):
            for substitute in ('', row+'\n'+row+'\n'):
                with self.subTest(row=row[:32]), self.assertRaises(ValueError):
                    c.inspect(*bundle(start=start.replace((row+'\n').encode(), substitute.encode())))
        for old, new in [(c.INSTALLED_KERNEL[3], 'profile=16 ram-mib=1536 kernel=15128968 initrd=38792704'),
                         ('installed1280', 'profile16'), ('installer-capable=0', 'installer-capable=1'),
                         ('ram-mib=1280', 'ram-mib=1536'), ('mapped=1342177280', 'mapped=1610612736'),
                         ('e820-ram=1341784064', 'e820-ram=1610219520'), ('kernel=15128968', 'kernel=4096'),
                         ('initrd=38792704 initrd-at=4df01000', 'initrd=9015808 initrd-at=4fb66000'),
                         ('initrd=38792704', 'initrd=19657493'), ('initrd-at=4df01000', 'initrd-at=5df01000'),
                         ('overlay-cap=134217728', 'overlay-cap=268435456'),
                         ('overlay-file-bytes=134164480', 'overlay-file-bytes=0'),
                         ('metadata-workspace-bytes=3050576', 'metadata-workspace-bytes=2653264'),
                         ('compressed-bytes=682305938', 'compressed-bytes=682305939'),
                         ('mode=rw', 'mode=ro'), ('original-sha256=32cf', 'original-sha256=99cf'),
                         ('graphics-boot-budget', 'extended-boot-budget'), ('max-calls=1650000', 'max-calls=1100000'),
                         ('payload-bytes=14891027', 'payload-bytes=14900000'), ('flags=7', 'flags=6'),
                         ('software-renderer=0', 'software-renderer=1'), ('input-evdev index=0', 'input-evdev index=1')]:
            self.assertIn(old.encode(), start)
            with self.subTest(old=old), self.assertRaises(ValueError):
                c.inspect(*bundle(start=start.replace(old.encode(), new.encode())))

    def test_no_retroactive_credit(self):
        # Even a resealed synthetic transcript with otherwise valid new rows cannot bless a known release.
        for binary in (G05, G06):
            self.assertIn(binary, c.LEGACY)
            with self.assertRaises(ValueError):
                c.inspect(*bundle(binary=binary))
        for mode in (0, 1, 2):
            opts = dict(backing=mode == 1, backing_v2=mode == 2)
            rows = group(2, mode).splitlines(keepends=True)
            for cut in (3, 2, 1):
                with self.assertRaises(ValueError):
                    c.inspect(*bundle(mode=mode, tail=b''.join(rows[:cut] + rows[cut+1:])), **opts)
            with self.assertRaises(ValueError):
                c.inspect(*bundle(mode=mode, tail=group(2, mode).replace(b'nonempty=2', b'nonempty=1')
                                  .replace(b'payload-bytes=16', b'payload-bytes=8')), **opts)
        old = lambda n: b''.join(group(n).splitlines(True)[:3])
        with self.assertRaisesRegex(ValueError, 'gpu-submit-stats'):
            c.inspect(*bundle(first=old(1), tail=old(2)))

    def test_no_implicit_backing_selector(self):
        for mode in (1, 2):
            case = bundle(mode=mode)
            for flags in ({}, {'backing':mode==2, 'backing_v2':mode==1}):
                with self.assertRaises(ValueError):
                    c.inspect(*case, **flags)
        refused = quota.full(2, refused=1, attempts=131, last_rejection='sg-limit')
        with self.assertRaises(c.SgLimitRefused):
            c.inspect(*bundle(first=group(1)+quota.full(1), tail=group(2)+refused), backing_v2=True)

    def test_cli_measured_receipt_and_nondisclosure(self):
        m, binary, argv, log = bundle()
        files = {'interval.json':json.dumps(m).encode(), 'runner.log':log, 'argv.nul':argv}
        opts = ['check_submits', '.', '--interval-sha256', c.sha(files['interval.json']), '--binary-sha256', binary]
        def read(path, size, digest):
            d = files[path.name]
            c.need(len(d) <= size and c.sha(d) == digest, 'pin')
            return d
        for extra, code in [([], 0), (['--gpu-backing-v1'], 1), (['--gpu-backing-v2'], 1)]:
            out, err = io.StringIO(), io.StringIO()
            with patch.object(c, 'read', read), patch.object(c.sys, 'argv', opts + extra), \
                 patch.object(c.sys, 'stdout', out), patch.object(c.sys, 'stderr', err):
                self.assertEqual(c.main(), code)
            self.assertEqual(bool(err.getvalue()), bool(code))
            self.assertEqual(bool(out.getvalue()), not code)
            self.assertNotIn(INITRD, out.getvalue())

    def test_existing_glx_reader_with_installed_outer_interval(self):
        # Reuse the in-memory GLX fixture and its unmodified checker. No real
        # session, runner or serial archive is opened.
        glx = Path(__file__).resolve().parents[1] / 'p1-glx-control-queue-20261220'
        with patch.object(sys, 'path', [str(glx), *sys.path]):
            import test_application as client
        self.assertIs(client.r.host, c)
        for empty in (0, 1, 2):
            app, files = client.build(empty)
            old = json.loads(files['interval.json'])
            tail = files['runner.log'][old['left']['prefix_bytes']:]
            meta, _, raw, log = bundle(tail=tail)
            for when in ('before', 'after'):
                meta['right'][when]['monotonic_ns'] = old['right'][when]['monotonic_ns']
            files.update({'argv.nul': raw, 'runner.log': log, 'interval.json': json.dumps(meta).encode()})
            if empty == 2:
                with self.assertRaises(ValueError):
                    client.evaluate(app, files, full=True)
            else:
                answer = client.evaluate(app, files, full=True)
                self.assertEqual(answer['enclosing_host_check']['subject_nonempty_min'], 2-empty)
                self.assertFalse(answer['hardware_acceleration_confirmed'])


if __name__ == '__main__':
    unittest.main()
