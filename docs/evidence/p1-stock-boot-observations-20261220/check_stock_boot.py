#!/usr/bin/env python3
"""Locate Ubuntu boot records in one independently sealed, passive serial prefix."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import stat

# Fixed lengths refer to the raw stored bytes, including terminal escapes.
HISTORY = {
    'S34': ('p1-s34-rootfs-systemd-20261219/serial.raw.bin', 26638,
            'e6177578b453ef6e1d2ec7ebbd1f7114013eadf3761d2ff25771a2d8c74670f6'),
    'S35': ('p1-s35-systemd-first-pixel-pivot-20261219/serial.log', 27080,
            'b514e34741bd396ddea7352985686c93f9f872f63cc896090f09b2af609f6833'),
    'QEMU03_before_input': ('p1-stock-ubuntu-20261218/qemu-plasma-control-03/'
                            'qemu-stock-plasma-03/serial.log', 40638,
                            '1c64e36b5b5e39dc547f0cbf77d666633e2a319e09dcedeefca06a63ac968e9d'),
    'QEMU_multi_user_prefix': ('p1-stock-ubuntu-20261218/qemu-stock-systemd/serial.log', 36215,
                               '387a99d6a6e2ee5e221ffce92ba238a2024d8b5360f7650a1ab3a74ae93229b8'),
    'S30_diagnostic_prefix': ('p1-stock-gpu-20261218/physical-s30/final-01/serial.log', 25417,
                              '3e7eeb8f631295c4eb8b3b3e5552cf71af1ff0aba4b0c58dd5c990c2b1954b0c'),
    'S31_panic': ('p1-stock-compressed-s31-20261218/final-01/snapshot/sample-31/serial.log', 28108,
                  'ae4dae743e3eb4931537b40850532d5158edf2e5b24a87f4f5ef44a882b8bc20'),
}
MAXIMUM = 2 << 20
ROOT = '8f40a6a7-43c6-40df-8fe1-000000000002'
COMMAND = ('console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 '
           'root=UUID='+ROOT+' ro rootwait systemd.unit=graphical.target nolapic noapic acpi=off hpet=disable')
SLOTS = {
    'block': ('512', 'f0000000', 'f00001ff', '5'),
    'network': ('512', 'f0002000', 'f00021ff', '7'),
    'gpu': ('512', 'f0003000', 'f00031ff', '9'),
    'touch': ('4K', 'f0004000', 'f0004fff', '10'),
    'gamepad': ('4K', 'f0005000', 'f0005fff', '11'),
}
DEVICES = [f'virtio_mmio.device={size}@0x{low}:{irq}' for size, low, high, irq in SLOTS.values()]
MODULES = 'modules_load=virtio_gpu,virtio_input'
PLANS = {'S35': tuple(SLOTS), 'S36': ('block', 'gpu', 'touch', 'gamepad')}
S36_COMMAND = 'console=tty0 '+COMMAND+' fbcon=nodefer '+MODULES
COMMANDS = {'S35': ' '.join(DEVICES+[COMMAND]),
            'S36': ' '.join([DEVICES[i] for i in (0, 2, 3, 4)]+[S36_COMMAND])}
SCHEMA = 'p1-stock-boot-observations-v2'
CORE = ('linux_6_8_151', 'kernel_command', 'vda_3g', 'run_init', 'root_ro',
        'init_bottom_done', 'main_systemd_255', 'arch_x86_64', 'ubuntu_24_04_5')
UDEVD = 'Rule-based Manager for Device Events and Files'
UNITS = {
    'modprobe@drm.service': ('Finished', 'drm_modprobe_finished', 'Load Kernel Module drm'),
    'systemd-modules-load.service': ('Finished', 'modules_load_finished', 'Load Kernel Modules'),
    'systemd-udev-trigger.service': ('Finished', 'coldplug_trigger_finished', 'Coldplug All udev Devices'),
    'systemd-udevd.service': ('Started', 'udevd_started', UDEVD),
    'systemd-logind.service': ('Started', 'logind_started', 'User Login Management'),
    'sddm.service': ('Started', 'sddm_started', 'Simple Desktop Display Manager'),
    'user@1000.service': ('Started', 'user_1000_manager_started', 'User Manager for UID 1000'),
    'multi-user.target': ('Reached target', 'multi_user_target', 'Multi-User System'),
    'graphical.target': ('Reached target', 'graphical_target', 'Graphical Interface'),
}
LATER = ('root_rw', 'coldplug_trigger_finished', 'udevd_started', 'virtio_gpu_initialized',
         'gpu_slot_drm', 'touch_slot_input', 'gamepad_slot_input',
         'logind_started', 'sddm_started', 'user_1000_manager_started', 'graphical_target')
STAMP = re.compile(r'\[ *[0-9]{1,10}\.[0-9]{6}\] (.+)')
REGISTER = re.compile(r'virtio-mmio: Registering device virtio-mmio\.([0-9]+) at '
                      r'0x([0-9a-f]{8})-0x([0-9a-f]{8}), IRQ ([0-9]+)\.')
DRM = re.compile(r'\[drm\] Initialized virtio_gpu 0\.1\.0 0 for virtio-mmio\.([0-9]+) on minor [0-9]+')
INPUT = re.compile(r'input: [ -~]{1,160} as /devices/(?:platform/)?virtio-mmio-cmdline/'
                   r'virtio-mmio\.([0-9]+)/virtio[0-9]+/input/input[0-9]+')
SGR = re.compile(rb'\x1b\[[0-9;]{0,20}m')
KERNEL = {
    'vda_3g': r'virtio_blk virtio[0-9]+: \[vda\] 6291456 512-byte logical blocks \(3\.22 GB/3\.00 GiB\)',
    'run_init': r'Run /init as init process',
    'root_ro': rf'EXT4-fs \(vda\): mounted filesystem {ROOT} ro with ordered data mode\. Quota mode: none\.',
    'root_rw': rf'EXT4-fs \(vda\): re-mounted {ROOT} r/w\.',
    'fbcon_deferred': r'fbcon: Deferring console take-over',
    'virtio_gpu_fb': r'virtio-mmio virtio-mmio\.[0-9]+: \[drm\] fb[0-9]+: virtio_gpudrmfb frame buffer device',
    'drm_error': (r'(?:virtio[-_]mmio virtio-mmio\.[0-9]+: )?'
                  r'\[drm(?::[A-Za-z0-9_]+(?: \[[a-z0-9_]+\])?)?\] \*ERROR\* .+'),
    'kernel_panic': r'Kernel panic - not syncing: .+',
}
SYSTEMD = {
    'autofs4_message': r"Inserted module 'autofs4'",
    'main_systemd_255': r'systemd 255\.4-1ubuntu8\.19 running in system mode .+',
    'arch_x86_64': r'Detected architecture x86-64\.',
    'hostname_message': r'Hostname set to <[A-Za-z0-9.-]+>\.',
    'transient_machine_id': r'Installed transient /etc/machine-id file\.',
    'graphical_target_queued': r'Queued start job for default target graphical\.target\.',
}
LIMITS = ('live_device_proven', 'input_free_proven', 'stock_binary_identity_proven',
          'cow_proven', 'input_driver_link_proven',
          'render_node_proven', 'seat_or_active_vt_proven', 'plasma_session_proven',
          'guest_3d_proven', 'physical_frame_proven')


def need(ok):
    if not ok:
        raise ValueError('invalid prefix or pin')


def digest(data):
    return hashlib.sha256(data).hexdigest()


def read_prefix(path, size, pin):
    need(type(size) is int and 0 < size <= MAXIMUM and re.fullmatch('[a-f0-9]{64}', pin))
    info = path.lstat()
    need(stat.S_ISREG(info.st_mode) and info.st_size >= size)
    with path.open('rb') as f:
        data = f.read(size)
    need(len(data) == size and digest(data) == pin)
    return data


def matches_reference(cmd):
    # The serial expansion of the S35 command. This is a comparator, never a launcher.
    words = cmd.split(' ')
    if words[:len(DEVICES)] != DEVICES:
        return False
    words = words[len(DEVICES):]
    if words[:1] == ['console=tty0']:
        words.pop(0)
        if 'fbcon=nodefer' in words:
            words.remove('fbcon=nodefer')
    if MODULES in words:
        words.remove(MODULES)
    return words == COMMAND.split()


def scan(data, plan=None):
    need(plan is None or plan in PLANS)
    need(0 < len(data) <= MAXIMUM and 0 < data.count(b'\n') <= 65536)
    lines = data.split(b'\n')
    observed, issues, slots = {}, {}, {}
    expected = PLANS.get(plan, ())
    registered, cmd_profile = [], None
    skipped = 0
    boundary = None

    def mark(key):
        rec = observed.setdefault(key, dict(first=line, count=0))
        rec['count'] += 1

    def warn(key, where=None):
        issues.setdefault(key, where or line)

    for line, raw in enumerate(lines[:-1], 1):
        need(len(raw) <= 16384)
        # systemd's terminal status rows also occur with CR CR LF.
        raw = raw.removesuffix(b'\r').removesuffix(b'\r')
        try:
            text = SGR.sub(b'', raw).decode('utf-8')
        except UnicodeDecodeError:
            skipped += 1
            continue
        if not text.isprintable():
            skipped += 1
            continue
        if re.match(r'^(?:[\w.-]+ login:|(?:root|p1)@|skrillex-stock-gpu#|\(initramfs\)|P1-PLASMA-)', text):
            boundary = line
            break
        if text == 'Begin: Running /scripts/init-bottom ... done.':
            mark('init_bottom_done')
        if text == 'Welcome to Ubuntu 24.04.5 LTS!':
            mark('ubuntu_24_04_5')
        if re.fullmatch(r'Ubuntu 24\.04\.5 LTS [A-Za-z0-9.-]+ ttyS0', text):
            mark('serial_getty_banner')
        if text.startswith('P1GPU-BEGIN:'):
            mark('diagnostic_init')
        stamp = STAMP.fullmatch(text)
        k = stamp[1] if stamp else ''
        if k.startswith('Linux version '):
            need('linux_6_8_151' not in observed and k.startswith('Linux version 6.8.0-151-generic '))
            mark('linux_6_8_151')
        if 'linux_6_8_151' not in observed:
            need(not observed)
            continue
        if k.startswith('Kernel command line: '):
            need('kernel_command' not in observed)
            mark('kernel_command')
            cmd = k.removeprefix('Kernel command line: ')
            cmd_profile = next((name for name, spec in COMMANDS.items() if cmd == spec), None)
            if matches_reference(cmd):
                mark('s35_command_family')
            elif cmd_profile == 'S36':
                mark('s36_command_exact')
            elif not plan:
                warn('command_differs_from_s35_family')
            if plan and plan != cmd_profile:
                warn('command_plan_mismatch')
            for flag, key in [(MODULES, 'module_option'), ('console=tty0', 'tty0_option'),
                              ('fbcon=nodefer', 'fbcon_option')]:
                if flag in cmd.split():
                    mark(key)
        if m := REGISTER.fullmatch(k):
            need(m[1] not in slots)
            slot = next((name for name, spec in SLOTS.items() if spec[1:] == m.group(2, 3, 4)), None)
            index = len(registered)
            registered.append(slot or 'other')
            slots[m[1]] = slot
            if slot:
                need('mmio_'+slot not in observed)
                mark('mmio_'+slot)
            if plan:
                if slot not in expected:
                    warn('unexpected_mmio_'+(slot or 'other'))
                if m[1] != str(index) or index >= len(expected) or slot != expected[index]:
                    warn('mmio_order_or_index')
                if slot not in expected or m[1] != str(expected.index(slot)):
                    slots[m[1]] = None
        elif k.startswith('virtio-mmio: Registering device '):
            warn('malformed_mmio_registration')
        if m := DRM.fullmatch(k):
            mark('virtio_gpu_initialized')
            if slots.get(m[1]) == 'gpu':
                mark('gpu_slot_drm')
            else:
                warn('drm_transport_unmatched')
        if m := INPUT.fullmatch(k):
            mark('virtio_input_path')
            slot = slots.get(m[1])
            if slot in ('touch', 'gamepad'):
                mark(slot+'_slot_input')
            else:
                warn('input_transport_unmatched')
        # Optional forwarded diagnostic. No stock console is required to print it.
        if m := re.fullmatch(r"systemd-modules-load\[[1-9][0-9]*\]: Inserted module "
                             r"'(virtio_gpu|virtio_input|virtio_dma_buf)'\.?", k):
            mark(m[1]+'_insert_notice')
        for key, pattern in KERNEL.items():
            if re.fullmatch(pattern, k):
                mark(key)
        if k.startswith('EXT4-fs (vda): mounted filesystem ') and not re.fullmatch(KERNEL['root_ro'], k):
            warn('unexpected_root_mount')
        if k.startswith('EXT4-fs (vda): re-mounted ') and not re.fullmatch(KERNEL['root_rw'], k):
            warn('unexpected_root_remount')
        if 'drm_error' in observed:
            warn('drm_error')
        if 'kernel_panic' in observed:
            warn('panic')
            boundary = line
            break
        pid1 = k.startswith('systemd[1]: ')
        msg = k.removeprefix('systemd[1]: ') if pid1 else ''
        if pid1:
            for key, pattern in SYSTEMD.items():
                if re.fullmatch(pattern, msg):
                    mark(key)
        # Bare unit mentions, queued jobs, starts and failures are not completions.
        success = msg if pid1 else text[9:] if text.startswith('[  OK  ] ') else ''
        failure = msg if pid1 else text[9:] if text.startswith('[FAILED] ') else ''
        for unit, (verb, key, description) in UNITS.items():
            prefix = f'{verb} {unit} - '
            # The two retained QEMU status displays clip this description at 79 columns.
            if success == prefix+description+'.' or (description == UDEVD and
                    success == prefix+UDEVD[:2]+'\u2026'+UDEVD[-34:]+'.'):
                mark(key)
            elif success.startswith(prefix):
                warn('description_mismatch_'+key)
            if re.match(r'(?:Failed to start |Failed to reach target )'+re.escape(unit)+r'(?: |\.|$)', failure):
                warn('failed_unit_'+unit)
            if msg.startswith(unit+': Failed ') or msg.startswith('Stopped '+unit+' - '):
                warn('failed_or_stopped_unit_'+unit)
        if msg.startswith('Starting systemd-udev-trigger.service - ') or text.startswith(
                '         Starting systemd-udev-trigger.service - '):
            mark('coldplug_trigger_start_notice')
    need('linux_6_8_151' in observed)
    for key in CORE:
        if key in observed and observed[key]['count'] != 1:
            warn('repeated_'+key, observed[key]['first'])
    # Disjoint timelines. Drivers may initialize while the trigger job is pending.
    def order(before, after):
        if before in observed and after in observed and observed[before]['first'] >= observed[after]['first']:
            issues['order_'+before+'_before_'+after] = observed[after]['first']

    for i, stage in enumerate(CORE):
        for later in CORE[i+1:]:
            order(stage, later)
    for _, key, _ in UNITS.values():
        order('main_systemd_255', key)
    for pair in [('root_ro', 'root_rw'), ('main_systemd_255', 'root_rw'),
                 ('coldplug_trigger_start_notice', 'coldplug_trigger_finished'),
                 ('logind_started', 'sddm_started'), ('sddm_started', 'graphical_target'),
                 ('main_systemd_255', 'transient_machine_id')]:
        order(*pair)
    for key in ('gpu_slot_drm', 'touch_slot_input', 'gamepad_slot_input'):
        if 's35_command_family' in observed or 's36_command_exact' in observed:
            order('main_systemd_255', key)
    ordered, prev = [], 0
    for key in CORE:
        event = observed.get(key)
        if not event or event['count'] != 1 or event['first'] <= prev:
            break
        ordered.append(key)
        prev = event['first']
    track = CORE+LATER+tuple('mmio_'+slot for slot in (expected or SLOTS))
    missing = [slot for slot in expected if slot not in registered]
    comparison = dict(reference=plan, exact_command=cmd_profile,
                      expected_mmio=list(expected), registered_mmio=registered,
                      missing_mmio=missing)
    if plan:
        comparison.update(command_matches=cmd_profile == plan,
                          registration_sequence_matches=tuple(registered) == expected
                          and 'mmio_order_or_index' not in issues
                          and 'malformed_mmio_registration' not in issues)
    return dict(bytes=len(data), sha256=digest(data), complete_lines=len(lines)-1,
                comparison=comparison,
                partial_tail_bytes=len(lines[-1]), stop_line=boundary, skipped_control_rows=skipped,
                ordered_core=ordered, observed=observed, deviations=issues,
                unobserved=[k for k in track if k not in observed],
                **dict.fromkeys(LIMITS, False))


def historical(root):
    return {name: scan(read_prefix(root/path, length, seal), 'S35' if name in ('S34', 'S35') else None)
            for name, (path, length, seal) in HISTORY.items()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest='mode', required=True)
    modes.add_parser('historical').add_argument('root', type=Path)
    evidence = modes.add_parser('prefix')
    evidence.add_argument('file', type=Path)
    evidence.add_argument('--plan', choices=tuple(PLANS), required=True)
    evidence.add_argument('--bytes', type=int, required=True)
    evidence.add_argument('--sha256', required=True)
    args = parser.parse_args()
    try:
        if args.mode == 'historical':
            result = historical(args.root)
        else:
            result = scan(read_prefix(args.file, args.bytes, args.sha256), args.plan)
    except (OSError, ValueError, OverflowError):
        print(json.dumps(dict(prefix_checked=False)))
        return 2
    print(json.dumps(dict(schema=SCHEMA, records=result),
                     sort_keys=True, indent=2))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
