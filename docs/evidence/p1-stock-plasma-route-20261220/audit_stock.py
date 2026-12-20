#!/usr/bin/env python3
"""Reproduce the S33-S35 early graphics audit. Reads the stock image without mounting it."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
import re
import subprocess


K = '6.8.0-151-generic'
BASE = '32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202'
COMPRESSED = '6877e6f862d7812c061b192add26ac849f6bd8ed00d15eececda9ba590d35863'
EXPANDED = 'fa8616079b7f71ac7bbe011c8a169395a29a215497d177f749bb4de404a05874'
S3 = 'p1-stock-amd64v1-s33-20261218/'
S4 = 'p1-s34-rootfs-systemd-20261219/'
S5 = 'p1-s35-systemd-first-pixel-pivot-20261219/'
N5 = 'p1-native09-physical-s35-20261219/'
PINS = {
    S3+'terminal-observation-01.json': '8a704fadd02e86402fbf7a87fe92b3d094d938067fd4e5ff8a2ff38ef18d9bb5',
    S3+'final-archive-02.json': 'c4664282ddef0b6340b7bbe8e4fce9af3cd0cfa5c33a4f85db4afd208b9c76e3',
    S4+'serial.raw.bin': 'e6177578b453ef6e1d2ec7ebbd1f7114013eadf3761d2ff25771a2d8c74670f6',
    S4+'local-verification.json': '5c608bcdc0658e22b3adb6fcd0a9305161c5b121b9a2588b7fffdc8646e76b3d',
    'p1-s34-userspace-20261219/original-init-binding.json': 'ad29bd6beacb8ad4d8c9c25e67b615831b248bdda6fc374e1e55a9a6da63e85d',
    S5+'serial.log': 'b514e34741bd396ddea7352985686c93f9f872f63cc896090f09b2af609f6833',
    S5+'final-inputs.sha256': '7ebe93ef50000da89756fcd7be1fdf30312df0d7830d36686e15e5d88cb71218',
    S5+'outcome.json': 'e97b68dc6bff8c81ee443335ed306d5bd91d66bae84652cd3440a82c52ba4142',
    S5+'archive-verification-summary.json': '466700ff702050eedb92d79e89eefa55e6317649dab358b2626392c93a7f0ec7',
    N5+'checkpoint.json': 'e2dbb90e288d3299552248750807393d02ed7750b02d7379d9f584e74257c3d9',
    'p1-s35-running-diagnostics-20261219/native09-graphics-readiness-review.json':
        '567d4cc37fd48b4ecdbc746178d5087098734e8640dcecb4e0808e2a65fec57f',
}


def require(ok):
    if not ok:
        raise ValueError('input or structural assertion failed')


def sha(b):
    return hashlib.sha256(b).hexdigest()


def archive(buf, pos=0):
    """Parse one newc stream, retaining member offsets, never extracting names."""
    out = {}
    while True:
        head = buf[pos:pos+110]
        require(re.fullmatch(rb'070701[0-9a-fA-F]{104}', head))
        size = int(head[54:62], 16)
        length = int(head[94:102], 16)
        end = pos+110+length
        require(length >= 2 and end <= len(buf) and buf[end-1] == 0)
        name = buf[pos+110:end-1].decode('ascii')
        require(name not in out and '\0' not in name)
        start = (end+3) & ~3
        require(start+size <= len(buf))
        out[name] = (pos, start, size)
        pos = (start+size+3) & ~3
        if name == 'TRAILER!!!':
            require(size == 0)
            return out, pos


def unpack(blob, binding):
    require(len(blob) == 19657493 and sha(blob) == COMPRESSED)
    first, pos = archive(blob)
    cut = len(blob)-len(blob[pos:].lstrip(b'\0'))
    require(blob[cut:cut+2] == b'\x1f\x8b')
    buf = blob[:cut]+gzip.decompress(blob[cut:])
    require(len(buf) == binding['input_bytes'] and sha(buf) == binding['input_sha256'] == EXPANDED)
    second, end = archive(buf, cut)
    require(not buf[end:].strip(b'\0') and len(first)+len(second) == binding['entries_including_trailers'])
    require('init' not in first)
    meta = binding['member']
    require(second['init'] == (meta['header_offset'], meta['data_offset'], meta['bytes']))
    index = {**first, **second}

    def content(name):
        _, start, size = index[name]
        return buf[start:start+size]

    require(sha(content('init')) == meta['sha256'])
    require(b'load_modules' in content('init') and b'/conf/modules' in content('scripts/functions'))
    require(b'udevadm trigger --type=devices --action=add' in content('scripts/init-top/udev'))
    require(b'kmod load' in content('usr/lib/udev/rules.d/80-drivers.rules'))
    require('conf/modules' not in index and 'scripts/init-top/framebuffer' not in index)
    modules = [n for n in index if re.search(r'\.ko(?:\.\w+)?$', n)]
    require(len(modules) == 148 and not any(re.search('virtio[-_](gpu|input|dma_buf)', n) for n in index))
    require(not re.search(rb'\b(?:modules[-_]load|rd\.modules[-_]load)\b', content('init')))
    return dict(image_bytes=len(blob), image_sha256=COMPRESSED, uncompressed_prefix_bytes=cut,
                gzip_tail_bytes=len(blob)-cut, expanded_bytes=len(buf), expanded_sha256=EXPANDED,
                entries_with_trailers=[len(first), len(second)], init_sha256=meta['sha256'],
                module_count=len(modules), virtio_modules=sorted(n.split('/')[-1] for n in modules if 'virtio' in n),
                conf_modules_present=False, init_top_framebuffer_present=False, early_udev_trigger=True)


class Image:
    def __init__(self, path):
        self.path = path.resolve(strict=True)
        require(self.path.is_file() and self.path.stat().st_size == 3221225472)
        self.before = self.identity()
        h = hashlib.sha256()
        with self.path.open('rb') as f:
            for block in iter(lambda: f.read(4 << 20), b''):
                h.update(block)
        require(h.hexdigest() == BASE)

    def identity(self):
        s = self.path.stat()
        return s.st_dev, s.st_ino, s.st_size, s.st_mtime_ns, s.st_ctime_ns

    def query(self, op, name):
        require(op in ('cat', 'stat', 'ls -p') and re.fullmatch(r'/[a-zA-Z0-9_@./-]+', name))
        result = subprocess.run(['/usr/sbin/debugfs', '-R', op+' '+name, str(self.path)],
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True)
        require(len(result.stderr.splitlines()) == 1 and result.stderr.startswith(b'debugfs '))
        return result.stdout

    def cat(self, name):
        return self.query('cat', name)

    def link(self, name, target):
        require(('Fast link dest: "'+target+'"').encode() in self.query('stat', name))

    def listing(self, name):
        return [r.split('/')[5] for r in self.query('ls -p', name).decode().splitlines()
                if r and r.split('/')[5] not in ('.', '..')]


def kernel(im):
    conf = im.cat('/boot/config-'+K)
    keys = ('VIRTIO VIRTIO_MMIO VIRTIO_MMIO_CMDLINE_DEVICES VIRTIO_BLK VIRTIO_NET DRM '
            'DRM_VIRTIO_GPU VIRTIO_INPUT INPUT_EVDEV VT VT_CONSOLE VT_HW_CONSOLE_BINDING '
            'SERIAL_8250_CONSOLE DRM_FBDEV_EMULATION FRAMEBUFFER_CONSOLE '
            'FRAMEBUFFER_CONSOLE_DEFERRED_TAKEOVER DUMMY_CONSOLE').split()
    settings = {k: 'm' if k in ('DRM_VIRTIO_GPU','VIRTIO_INPUT') else 'y' for k in keys}
    for k, v in settings.items():
        require(('CONFIG_'+k+'='+v).encode() in conf.splitlines())
    d = '/usr/lib/modules/'+K+'/'
    deps, aliases = im.cat(d+'modules.dep'), im.cat(d+'modules.alias')
    result = {}
    for module, alias in [('virtio_gpu', '10'), ('virtio_input', '12'), ('virtio_dma_buf', '')]:
        fn = module.replace('_gpu', '-gpu')+'.ko.zst'
        row, = [l for l in deps.decode().splitlines() if l.partition(':')[0].endswith('/'+fn)]
        path, _, req = row.partition(':')
        dep = 'virtio_dma_buf' if module == 'virtio_gpu' else ''
        require(req.strip() == ('kernel/drivers/virtio/virtio_dma_buf.ko.zst' if dep else ''))
        data = im.cat(d+path)
        body = subprocess.run(['/usr/bin/zstd', '-dc'], input=data, stdout=subprocess.PIPE, check=True).stdout
        require(body.endswith(b'~Module signature appended~\n'))
        require(('name='+module+'\0').encode() in body and ('vermagic='+K+' ').encode() in body)
        require(('depends='+dep+'\0').encode() in body)
        pattern = 'virtio:d000000'+alias+'v*' if alias else None
        if pattern:
            require(('alias '+pattern+' '+module).encode() in aliases.splitlines())
            require(('alias='+pattern+'\0').encode() in body)
        result[module] = dict(file=path, sha256=sha(data), depends=dep or None, modalias=pattern,
                              signature_trailer=True)
    for base in ('/etc/modprobe.d','/usr/lib/modprobe.d'):
        for fn in im.listing(base):
            if fn.endswith('.conf'):
                require(not re.search(rb'(?m)^[^#\n]*virtio', im.cat(base+'/'+fn)))
    return dict(config=settings, kernel_release=K, modules=result)


def stock(im):
    conf = im.cat('/etc/initramfs-tools/initramfs.conf')
    require(b'MODULES=most' in conf.splitlines() and b'FRAMEBUFFER=' not in conf)
    require(not im.listing('/etc/initramfs-tools/conf.d'))
    for path in ('/etc/modules','/etc/initramfs-tools/modules'):
        require(not any(l.strip() and not l.startswith(b'#') for l in im.cat(path).splitlines()))
    im.link('/etc/modules-load.d/modules.conf', '../modules')
    im.link('/etc/systemd/system/default.target', '/usr/lib/systemd/system/graphical.target')
    im.link('/etc/systemd/system/display-manager.service', '/lib/systemd/system/sddm.service')
    im.link('/etc/systemd/system/getty.target.wants/getty@tty1.service', '/usr/lib/systemd/system/getty@.service')
    sysd = '/usr/lib/systemd/system/'
    user = '/usr/lib/systemd/user/'
    for parent, target in [(sysd+'sysinit.target', 'systemd-udev-trigger.service'),
                           (sysd+'sysinit.target', 'systemd-modules-load.service'),
                           (sysd+'multi-user.target', 'systemd-logind.service'),
                           (sysd+'sockets.target', 'dbus.socket'), (user+'sockets.target', 'dbus.socket')]:
        im.link(parent+'.wants/'+target, '../'+target)
    hooks = '/usr/share/initramfs-tools/'
    script = im.cat(hooks+'hook-functions')
    require(b'minimal_drm' not in next(l for l in script.splitlines() if b'set -- base hw_random' in l))
    require(b'modules_load\0' in im.cat('/usr/lib/systemd/systemd-modules-load'))
    for path in ('/usr/bin/sddm', '/usr/lib/systemd/systemd-logind'):
        require(b'/dev/tty0\0' in im.cat(path))
    rules = '/usr/lib/udev/rules.d/'
    checks = {
        '/usr/sbin/mkinitramfs': ['run_scripts_optional /usr/share/initramfs-tools/hooks'],
        hooks+'hooks/framebuffer': ['OPTION=FRAMEBUFFER','auto_add_modules fbdev minimal_drm'],
        hooks+'hook-functions': ['set -- base hw_random', 'minimal_drm)', 'vboxvideo virtio-gpu', '|| eval test -n'],
        '/etc/fstab': ['8f40a6a7-43c6-40df-8fe1-000000000002 / ext4 defaults 0 1'],
        sysd+'systemd-remount-fs.service': ['Before=local-fs-pre.target local-fs.target'],
        sysd+'systemd-modules-load.service': ['ConditionKernelCommandLine=|modules-load', 'Before=sysinit.target'],
        sysd+'systemd-udev-trigger.service': ['ConditionPathIsReadWrite=/sys','trigger --type=all --action=add'],
        rules+'80-drivers.rules': ['ENV{MODALIAS}=="?*", RUN{builtin}+="kmod load"'],
        rules+'71-seat.rules': ['SUBSYSTEM=="drm", KERNEL=="card[0-9]*", TAG+="seat", TAG+="master-of-seat"'],
        rules+'70-uaccess.rules': ['KERNEL=="card*", TAG+="uaccess"', 'KERNEL=="renderD*", TAG+="uaccess"'],
        sysd+'systemd-logind.service': ['Wants=user.slice modprobe@drm.service','Wants=dbus.socket'],
        sysd+'graphical.target': ['Requires=multi-user.target', 'Wants=display-manager.service'],
        sysd+'getty@.service': ['ConditionPathExists=/dev/tty0'],
        sysd+'sddm.service': ['Conflicts=getty@tty1.service','systemd-logind.service', 'After=systemd-udev-settle.service'],
        '/etc/X11/default-display-manager': ['/usr/bin/sddm'],
        '/etc/sddm.conf.d/10-p1-software-control.conf': ['[Autologin]', 'User=p1','Session=plasmawayland.desktop','Relogin=false'],
        '/usr/share/wayland-sessions/plasmawayland.desktop': ['plasma-dbus-run-session-if-needed /usr/bin/startplasma-wayland'],
        user+'plasma-workspace-wayland.target': ['Requires=plasma-workspace.target','Requires=plasma-kwin_wayland.service'],
        user+'plasma-workspace.target': ['Requires=plasma-core.target'],
        user+'plasma-core.target': ['Wants=plasma-plasmashell.service'],
        user+'plasma-kwin_wayland.service': ['ExecStart=/usr/bin/kwin_wayland_wrapper --xwayland'],
        user+'plasma-plasmashell.service': ['ExecStart=/usr/bin/plasmashell --no-respawn'],
    }
    positions = {}
    for path, needles in checks.items():
        lines = im.cat(path).splitlines()
        positions[path] = [next(i for i, line in enumerate(lines, 1) if s.encode() in line) for s in needles]
    return positions


def audit(ev, path):
    files = {}
    for k, pin in PINS.items():
        raw = (ev/k).read_bytes()
        require(sha(raw) == pin)
        files[k] = json.loads(raw) if k.endswith('.json') else raw
    usage = files[N5+'checkpoint.json']
    args = usage['actual_runner_cmdline_display']
    seals = {p: h for h,p in (l.split() for l in files[S5+'final-inputs.sha256'].decode().splitlines())}
    initrd = '/run/p0/p1-stock-amd64v1-s32-01/initrd.img'
    require(initrd in args.split() and seals[initrd] == EXPANDED)
    gpu = files['p1-s35-running-diagnostics-20261219/native09-graphics-readiness-review.json']
    require(gpu['image_sha256'] == BASE and gpu['compressed_base_sha256'] == seals[args.split('--disk-zstd=')[1].split()[0]])
    require('--disk-cow-limit-mib=128' in args and '--disk-cow=' in args)
    probes = [files[S4+'serial.raw.bin'], files[S5+'serial.log']]
    for serial in probes:
        require(b'0xf0003000-0xf00031ff, IRQ 9' in serial and b'colour dummy device' in serial)
        require(b'console=ttyS0,115200' in serial and b'console=tty0' not in serial)
        require(b'EXT4-fs (vda): mounted filesystem' in serial and b' ro with ordered data mode' in serial)
        require(not re.search(rb'virtio.gpu|fbcon|\[drm\]', serial, re.I))
    require(b'Installed transient /etc/machine-id file' in probes[1])
    samples = [files[k] for k in [S3+'final-archive-02.json',S4+'local-verification.json',S5+'archive-verification-summary.json']]
    require(all(s['verified'] and s['cow_sha256'] == samples[0]['cow_sha256'] for s in samples))
    observation = files[S5+'outcome.json']
    admission = usage['final_admission']
    im = Image(path)
    require(sha(im.cat('/boot/vmlinuz-'+K)) == seals['/run/p0/p1-a6a743/s30/vmlinuz-'+K])
    blob = unpack(im.cat('/boot/initrd.img-'+K), files['p1-s34-userspace-20261219/original-init-binding.json'])
    result = dict(base_sha256=BASE, compressed_base_recorded_sha256=gpu['compressed_base_sha256'],
                  initrd=blob, stock=kernel(im), checked_line_numbers=stock(im),
                  mmio_devices=gpu['devices'], archives_checked=len(PINS),
                  cow_archive_bytes=samples[0]['cow_bytes'], shared_cow_sha256=samples[0]['cow_sha256'],
                  raw_status=[s['source_outcome']['raw_status'] for s in samples],
                  s33_init_proved=files[S3+'terminal-observation-01.json']['original_init_execution_proved'],
                  s35={k:observation[k] for k in ('last_sampled_retired','main_systemd_started',
                         'guest_gpu_resource_frames','presenter_clear_frames','kde_claimed')},
                  s35_admission={k:admission[k] for k in ('guest_bytes','cow_full_cap_including_metadata_bytes',
                          'remaining_unreserved_bytes','cma_free_preserved_bytes')},
                  guest_vt_active_verified=False, session_verified=False, hardware_acceleration_confirmed=False)
    require(im.before == im.identity())
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('evidence', type=Path)
    parser.add_argument('stock_ext4', type=Path)
    args = parser.parse_args()
    print(json.dumps(audit(args.evidence, args.stock_ext4), sort_keys=True, indent=2))
