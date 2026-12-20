#!/usr/bin/env python3
"""Offline review of a bounded Plasma probe. No guest or host operations."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'p1-g03-native11-physical-20261219'))
import renderer_report

QEMU = 'p1-stock-ubuntu-20261218/qemu-plasma-control-03/qemu-stock-plasma-03'
S33 = 'p1-stock-amd64v1-s33-20261218'
RESULT = 'c5fd889749195a05dfd78ec6a9d2b685fdd701cb35c75a3bf269bdd2563d2bc7'
REVIEW = '05d5a4f4d6b2a76ea6565176e26e0d156c401eb1bfb93f6edfdbc557fd43f6ee'
TERMINAL = '8a704fadd02e86402fbf7a87fe92b3d094d938067fd4e5ff8a2ff38ef18d9bb5'
HANDOFF = '0b3a20633466c089d3967c4f0665843701f20bba778a055b91d370f553d4a774'
LIMITS = dict(physical_session_verified=False, hardware_acceleration_confirmed=False,
              app_visible_on_panel_verified=False, submit_3d_attribution_verified=False)


def require(ok):
    if not ok:
        raise ValueError('inconsistent evidence')


def digest(data):
    return hashlib.sha256(data).hexdigest()


def read(path, pin, limit=1048576):
    require(not path.is_symlink() and path.is_file() and path.stat().st_size <= limit)
    with path.open('rb') as f:
        data = f.read(limit + 1)
    require(len(data) <= limit and digest(data) == pin)
    return data


def interval(serial, meta):
    size = meta['serial_prefix_bytes_before_input']
    nonce = meta['nonce']
    require(type(size) is int and 0 < size < len(serial))
    require(re.fullmatch('[a-f0-9]{32}', nonce) and nonce.encode() not in serial[:size])
    require(digest(serial[:size]) == meta['serial_prefix_sha256_before_input'])
    data = serial[size:].replace(b'\r\n', b'\n')
    marks = list(re.finditer(rb'(?m)^P1-PLASMA-([A-Z0-9-]+):([^\n]*)\n', data))
    require(len(marks) >= 3)
    rows = []
    for m in marks:
        tag = m[1].decode('ascii')
        key, sep, status = m[2].partition(b':')
        require(key == nonce.encode() and bool(sep) == bool(status))
        rows.append((tag, status.decode('ascii')))
    require(rows[0] == ('BEGIN', '') and rows[-1] == ('END', ''))
    require(len(dict(rows)) == len(rows))
    require(nonce.encode() not in data[marks[-1].end():])
    require(marks[0].start() != 0 or serial[size-1:size] == b'\n')
    return rows, [data[a.end():b.start()] for a, b in zip(marks, marks[1:])]


def user_processes(data, *, login1=None):
    # Archived controls can include additional columns. The future UID 1000
    # table must have one row per PID and cannot contain system owners.
    found = {}
    seen = {1, login1}
    for line in data.split(b'\n'):
        if not line:
            continue
        row = re.fullmatch(rb'[ \t]*([1-9][0-9]*)[ \t]+([^ \t]+)(?:[ \t].*)?', line)
        if login1 is not None:
            require(row is not None)
            pid = int(row[1])
            require(pid not in seen)
            seen.add(pid)
        if row and row[2] in (b'kwin_wayland', b'plasmashell', b'konsole', b'dolphin'):
            found.setdefault(row[2].decode(), []).append(int(row[1]))
    return found


def control(serial, meta):
    rows, parts = interval(serial, meta)
    require(rows == [('BEGIN', ''), ('PID1', 'systemd'), ('KERNEL', '6.8.0-151-generic'),
                     ('SESSION', '0'), ('SUPPORT', '0'), ('READY', ''), ('APPS', '0'),
                     ('KEYBOARD', '0'), ('END', '')])
    raw, sep, env = parts[4].partition(b'\x1b')
    require(sep)
    result = renderer_report.report(raw)
    require(result['kwin']['classification'] == 'software')
    clean = lambda b: re.sub(rb'\x1b\[[0-9;]*[mK]', b'', b)
    env = clean(sep + env).splitlines()
    require(b'XDG_SESSION_TYPE=wayland' in env and b'WAYLAND_DISPLAY=wayland-0' in env)
    final = clean(parts[7])
    seat = re.search(rb'(?m)^seat0\n\s*Sessions:\s*\*(\d+)$', final)
    require(seat and re.search(rb'(?m)^ +'+seat[1]+rb' +1000 +p1 +seat0 +tty\d+ +active ', final))
    ps = final.split(b'PID COMMAND         COMMAND\n', 1)[1].split(b'Module ', 1)[0]
    procs = user_processes(ps)
    require(set(procs) == {'kwin_wayland', 'plasmashell', 'konsole', 'dolphin'})
    return dict(ordered_markers=len(rows), active_p1_seat0=True, user_session_type='wayland',
                uid1000_processes=sorted(procs), kwin_renderer='software', support_exit=0,
                logind_show_session_type=None, explicit_dual_bus_owner_checks=None,
                process_override_audit=None, wayland_client_renderer=None)


def historical(evidence):
    q, s = evidence / QEMU, evidence / S33
    meta = json.loads(read(q / 'result.json', RESULT))
    review = json.loads(read(q.parent / 'independent-review.json', REVIEW))
    require(review['passed'] and review['nonce'] == meta['nonce'])
    artifacts = {}
    for name, info in meta['artifacts'].items():
        artifacts[name] = read(q / name, info['sha256'])
        require(len(artifacts[name]) == info['bytes'])
    qemu = control(artifacts['serial.log'], meta)
    qemu.update(artifacts_checked=len(artifacts), qemu_exit=meta['exit_code'],
                override_configuration_empty=meta['guest_renderer_override_environment'] == {},
                prior_png_review_passed=review['passed'], hardware_3d=False)
    read(s / 'GRAPHICS-ACCEPTANCE-HANDOFF.md', HANDOFF)
    obs = json.loads(read(s / 'terminal-observation-01.json', TERMINAL))
    s33 = {key: obs[key] for key in ('raw_status', 'original_init_execution_proved',
                                     'kde_proved', 'resource_frames')}
    return dict(qemu_control_03=qemu, s33=dict(s33, handoff_present=True), **LIMITS)


def unique(pairs):
    d = dict(pairs)
    require(len(d) == len(pairs))
    return d


def logind(data):
    fields = unique([line.split('=', 1) for line in data.decode('ascii').splitlines()])
    required = dict(Name='p1', User='1000', Seat='seat0', Class='user', Type='wayland',
                    Active='yes', State='active', Remote='no')
    require(required.items() <= fields.items())
    require(re.fullmatch('[a-zA-Z0-9_-]+', fields['Id']))
    require(re.fullmatch('[1-9][0-9]*', fields['Leader']))


# Names only, except these three deliberately selected session properties.
OVERRIDE = re.compile(rb'(?:LD_|LIBGL|MESA_|GALLIUM_|DRI_|__GL|__EGL|EGL_|GBM_|VK_|'
                      rb'KWIN_(?:DRM|COMPOSE|OPENGL|FORCE|USE|WAYLAND)|QT_(?:OPENGL|QUICK_BACKEND|'
                      rb'QPA_PLATFORM$|XCB_GL)|QSG_|LIBVA_|LIBDRM_|ZINK_|VIRGL_|WLR_)')


def environment(data, pid=None, compositor=False):
    lines = data.splitlines()
    header = b'1000' if pid is None else b'1000 ' + str(pid).encode()
    require(lines and lines[0] == header)
    values = {}
    for line in lines[1:]:
        name, sep, val = line.partition(b'=')
        require(re.fullmatch(rb'[A-Za-z_][A-Za-z_0-9]*', name) and name not in values)
        require(not OVERRIDE.match(name))
        require(not sep or name in (b'WAYLAND_DISPLAY', b'XDG_RUNTIME_DIR', b'XDG_SESSION_TYPE'))
        values[name] = val
    require(values.get(b'XDG_RUNTIME_DIR') == b'/run/user/1000' and b'PATH' in values)
    for key, expected in ((b'XDG_SESSION_TYPE', b'wayland'), (b'WAYLAND_DISPLAY', b'wayland-0')):
        require((compositor and key not in values) or values.get(key) == expected)


CORE = 'BOOT PID1 SDDM LOGIND LOGIN1 TARGET SOCKET PS KWINBUS SHELLBUS MANAGER KWINENV SHELLENV SUPPORT'.split()
CLIENT = ['EGLENV', 'EGLINFO']


def evidence(serial, meta):
    rows, parts = interval(serial, meta)
    tags = [k for k, _ in rows[1:-1]]
    require(tags in [CORE + ['RECHECK'], CORE + CLIENT + ['RECHECK']])
    require(not parts[-1] and all(re.fullmatch(r'0|[1-9][0-9]{0,2}', v) for _, v in rows[1:-1]))
    rc = {k: int(v) for k, v in rows[1:-1]}
    require(max(rc.values()) <= 255)
    data = dict(zip(tags, parts))
    require(all(b'\r' not in b and b'\x00' not in b and b'\x1b' not in b
                and meta['nonce'].encode() not in b and b'P1-PLASMA-' not in b for b in parts))
    require(re.fullmatch(rb'[0-9a-f]{8}-(?:[0-9a-f]{4}-){3}[0-9a-f]{12}\n', data['BOOT']))
    require(data['BOOT'] == data['RECHECK'] and data['BOOT'].strip().decode() == meta['guest_boot_id'])
    require(all(rc[t] == 0 for t in tags if t not in CLIENT))
    require(data['PID1'] == b'systemd\n' and data['SDDM'] == data['TARGET'] == b'active\n')
    require(data['SOCKET'] == b'')
    logind(data['LOGIND'])
    owners = []
    for tag in ('LOGIN1', 'KWINBUS', 'SHELLBUS'):
        require(re.fullmatch(rb'u [1-9][0-9]*\n', data[tag]))
        owners.append(int(data[tag][2:]))
    require(1 not in owners and len(set(owners)) == 3)
    pids = user_processes(data['PS'], login1=owners[0])
    require(pids.get('kwin_wayland') == owners[1:2] and pids.get('plasmashell') == owners[2:])
    environment(data['MANAGER'])
    environment(data['KWINENV'], owners[1], compositor=True)
    environment(data['SHELLENV'], owners[2])
    client_ok = 'EGLINFO' in rc and all(rc[t] == 0 for t in CLIENT)
    if client_ok:
        environment(data['EGLENV'])
    r = renderer_report.report(data['SUPPORT'], data['EGLINFO'] if client_ok else None)
    profiles = r['wayland_client']['profiles'] if client_ok else {}
    return dict(session_checks_passed=True, statuses=rc, dual_bus_owners_checked=True,
                session_override_scan_clear=True, app_processes=sorted(set(pids) & {'dolphin', 'konsole'}),
                kwin_renderer=r['kwin']['classification'], wayland_client_checked=client_ok,
                client_profiles={k: v['classification'] for k, v in profiles.items()},
                both_report_virgl=r['both_report_virgl'], **LIMITS)


def future(folder, pin):
    meta = json.loads(read(folder / 'receipt.json', pin, 8192), object_pairs_hook=unique)
    require(meta['schema'] == 'p1-plasma-probe-v1')
    require(re.fullmatch('[0-9a-f]{8}-(?:[0-9a-f]{4}-){3}[0-9a-f]{12}', meta['host_boot_id']))
    for key in ('host_pid', 'host_start_ticks', 'start_monotonic_ns', 'end_monotonic_ns'):
        require(type(meta[key]) is int and meta[key] > 0)
    require(meta['start_monotonic_ns'] < meta['end_monotonic_ns'])
    result = evidence(read(folder / 'serial.log', meta['serial_sha256'], 16 << 20), meta)
    return dict(receipt_sha256=pin, **result)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    cmd = parser.add_subparsers(dest='mode', required=True)
    cmd.add_parser('historical').add_argument('folder', type=Path)
    new = cmd.add_parser('future')
    new.add_argument('folder', type=Path)
    new.add_argument('--receipt-sha256', required=True)
    args = parser.parse_args()
    try:
        report = historical(args.folder) if args.mode == 'historical' else future(args.folder, args.receipt_sha256)
    except (OSError, ValueError, TypeError, KeyError, IndexError, RecursionError):
        raise SystemExit('Evidence missing, inconsistent, overridden or incomplete.')
    print(json.dumps(report, indent=2, sort_keys=True))
    if any(report.get('statuses', {}).values()):
        raise SystemExit(1)
