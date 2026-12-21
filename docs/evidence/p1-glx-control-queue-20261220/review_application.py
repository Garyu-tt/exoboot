#!/usr/bin/env python3
"""Verify one frozen guest GLX application's successful VirtIO GPU requests, offline only."""
import argparse
from collections import deque
import json
from pathlib import Path
import re
import sys
import uuid

from review_stock import BASE, EXE, K, KERNEL_BYTES, KERNEL_SHA, MAPPED, MOD_SHA, require, sha

HERE = Path(__file__).resolve().parent
for sibling in ['p1-plasma-session-20261220', 'p1-guest-3d-interval-20261220']:
    sys.path.insert(0, str(HERE.parent / sibling))
import check_session as session
import check_submits as host

SUBMIT = 0x207
OK = 0x1100
# Supported guest and Skrillex subset. Cursor traffic uses a different queue.
ALLOWED = {*range(0x100, 0x10a), *range(0x200, 0x208)}
EXPECTED = {0x100: 0x1101, 0x108: 0x1102, 0x109: 0x1103}
WIRE = re.compile(
    r' *[!-~]{1,16}-(?P<tid>[0-9]+) +\( *(?P<tgid>[0-9]+|-----)\) +\[000\] +[a-zA-Z0-9.#+!?<>*]+ +'
    r'(?P<seconds>[0-9]+)\.(?P<microseconds>[0-9]{6}): +virtio_gpu_cmd_(?P<event>queue|response): +'
    r'vdev=(?P<device>[0-9]+) vq=0 name=control type=0x(?P<type>[a-f0-9]+) flags=0x(?P<flags>0|1) '
    r'fence_id=(?P<fence>[0-9]+) ctx_id=(?P<ctx>[0-9]+) num_free=(?P<free>[0-9]+) seqno=(?P<seq>[0-9]+)')
APPROVED = re.compile(r'(?:Mesa )?virgl(?: \(' + re.escape(host.RENDERER) + r'\))?')
OWNER = ('host_pid', 'host_start_ticks', 'host_boot_id', 'guest_boot_id')
MAX_PID = (1 << 22) - 1
MAX32 = (1 << 32) - 1


def snapshot(s, guest):
    host.keys(s, 'guest_boot_id guest_ns pid start_ticks tasks uid exe_sha256 mapped_sha256 argv '
                 'render_dev driver virtio_index mmio stdout_inode stdout_bytes stdout_sha256')
    require(s['guest_boot_id'] == guest)
    for k in ('guest_ns', 'start_ticks', 'stdout_bytes', 'stdout_inode'):
        host.integer(s[k])
    host.integer(s['pid'], 1, MAX_PID)
    host.integer(s['uid'], 1000, 1000)
    require(s['argv'] == ['/usr/bin/glxgears', '-info'])
    require(s['exe_sha256'] == MAPPED[EXE] and s['mapped_sha256'] == MAPPED)
    host.integer(s['virtio_index'], 0, MAX32)
    require((s['render_dev'], s['driver'], s['mmio']) == ('226:128', 'virtio_gpu', 'f0003000'))
    tasks = s['tasks']
    require(type(tasks) is dict and 1 <= len(tasks) <= 256)
    for k, ticks in tasks.items():
        host.integer(host.decimal(k), 1, MAX_PID)
        host.integer(ticks, s['start_ticks'])
    require(tasks[str(s['pid'])] == s['start_ticks'])
    return {k: v for k, v in s.items() if k not in ('guest_ns', 'stdout_bytes', 'stdout_sha256')}


def app_output(data, left, right):
    require(len(data) == right['stdout_bytes'] <= 1024*1024 and left['stdout_bytes'] < len(data))
    for sample in (left, right):
        prefix = data[:sample['stdout_bytes']]
        require(prefix.endswith(b'\n') and sha(prefix) == sample['stdout_sha256'])
    require(re.fullmatch(rb'[ -~\n]+', data))
    rows = data.decode('ascii').split('\n')[:-1]
    banner = ['Running synchronized to the vertical refresh.  The framerate should be',
              'approximately the same as the monitor refresh rate.']
    if rows[:2] == banner:
        del rows[:2]
    require(len(rows) >= 6 and rows[0].startswith('GL_RENDERER   = '))
    name = rows[0][16:]
    require(APPROVED.fullmatch(name) and session.renderer_report.renderer(name) == 'virgl_candidate')
    require(re.fullmatch(r'GL_VERSION    = [0-9.]+(?: \(Compatibility Profile\))? '
                         r'Mesa 25\.2\.8(?:-0ubuntu0\.24\.04\.5)?', rows[1]))
    require(re.fullmatch(r'GL_VENDOR     = (?:Mesa(?:/X\.org)?|Red Hat(?:, Inc\.)?)', rows[2]))
    require(re.fullmatch(r'GL_EXTENSIONS = GL_[a-zA-Z0-9_]+(?: GL_[a-zA-Z0-9_]+)* ?', rows[3]))
    visual = re.fullmatch(r'VisualID ([1-9][0-9]*), 0x([0-9a-f]+)', rows[4])
    require(visual and int(visual[1]) == int(visual[2], 16))
    metrics = rows[5:]
    if metrics[:2] == banner:
        require(rows[0] == data.decode('ascii').split('\n', 1)[0])
        metrics = metrics[2:]
    for row in metrics:
        result = re.fullmatch(r'([1-9][0-9]*) frames in ([0-9]+\.[0-9]) seconds = +([0-9]+\.[0-9]{3}) FPS', row)
        require(result)
        frames, seconds, fps = int(result[1]), float(result[2]), float(result[3])
        require(0 < frames <= (1 << 31)-1 and 5 <= seconds <= 86400 and fps > 0)
        # One decimal for elapsed and three for frame rate. Allow rounding in both fields.
        require((seconds-.051)*(fps-.00051) <= frames <= (seconds+.051)*(fps+.00051))
    new = data[left['stdout_bytes']:].decode('ascii').splitlines()
    require(new and metrics[-len(new):] == new)
    return len(new)


def trace_records(data, meta, left, right):
    host.keys(meta, 'sha256 clock entries written overrun dropped commit_overrun')
    require(meta['clock'] == 'mono' and sha(data) == meta['sha256'])
    host.integer(meta['entries'], 4, 8192)
    host.integer(meta['written'], meta['entries'], meta['entries'])
    for k in ('overrun', 'dropped', 'commit_overrun'):
        host.integer(meta[k], 0, 0)
    require(0 < len(data) <= (2 << 20) and data.endswith(b'\n') and not re.search(rb'[^\x20-\x7e\n]', data))
    rows = data.decode('ascii').split('\n')[:-1]
    # The archived payload consists exclusively of the original event rows.
    require(len(rows) == meta['entries'])
    pending = deque()
    prior_seq = None
    prior_ns = left['guest_ns']
    prior_fence = 0
    subject = set()
    other = set()
    changed = set()
    ours = total = 0
    for row in rows:
        require(len(row) < 512)
        event = WIRE.fullmatch(row)
        require(event)
        d = event.groupdict()
        ns = int(d['seconds'])*10**9 + int(d['microseconds'])*1000
        # Ftrace rounds timestamps to microseconds. Require a guard at both boundaries.
        require(left['guest_ns'] + 1000 < ns < right['guest_ns'] - 1000 and ns >= prior_ns)
        prior_ns = ns
        tid = int(d['tid'])
        tgid = int(d['tgid']) if d['tgid'] != '-----' else None
        require(0 <= tid <= MAX_PID and (tgid is None or 0 <= tgid <= MAX_PID))
        require(int(d['device']) == left['virtio_index'] and int(d['free']) <= 256)
        seq, ctx, fence = (int(d[k]) for k in ('seq', 'ctx', 'fence'))
        require(0 < seq <= MAX32 and ctx <= MAX32 and fence < 1 << 64)
        cmd, fenced = int(d['type'], 16), d['flags'] == '1'
        require(fenced == bool(fence))
        if d['event'] == 'queue':
            require(cmd in ALLOWED and (prior_seq is None or seq == prior_seq + 1))
            prior_seq = seq
            if fenced:
                require(fence > prior_fence)
                prior_fence = fence
            own = str(tid) in left['tasks']
            require(own == (tgid == left['pid']))
            if 0x200 <= cmd <= SUBMIT:
                require(ctx > 0)
            if cmd in (0x200, 0x201):
                changed.add(ctx)
            if cmd == SUBMIT:
                require(tgid and tid and fenced)
                (subject if own else other).add(ctx)
            pending.append((seq, cmd, fence, ctx, own))
            require(len(pending) <= 256)
        else:
            require(pending)
            number, original, sent_fence, sent_ctx, own = pending.popleft()
            require(seq == number and cmd == EXPECTED.get(original, OK))
            # Skrillex echoes the context for fenced responses only.
            require(fence == sent_fence and ctx == (sent_ctx if sent_fence else 0))
            if original == SUBMIT:
                total += 1
                ours += int(own)
    require(not pending and ours >= 2 and len(subject) == 1 and not (subject & (other | changed)))
    return dict(control_pairs=len(rows)//2, successful_submits=total, subject_fenced_submits=ours,
                one_stable_submit_context=True)


def nonempty_bound(report, interval, app, observed):
    # Input report comes from the existing host verifier, never from supplied JSON.
    require(all(interval['identity'][k] == app['owner'][k] for k in OWNER))
    pair = report['pair']
    lo, hi = report['runner_clock_origin_bounds_ns']
    require(hi + pair['first']['elapsed-ns'] < app['host_start_ns'] <
            app['host_end_ns'] < lo + pair['last']['elapsed-ns'])
    delta = pair['delta']
    require(delta['resets'] == 0 and observed['successful_submits'] <= delta['completed'])
    # Every trace pair is inside this host span. In the least favorable assignment
    # every empty submission in that whole span was made by the subject.
    empty = delta['completed'] - delta['nonempty']
    require(0 <= empty < observed['subject_fenced_submits'])
    return dict(subject_nonempty_min=observed['subject_fenced_submits'] - empty,
                empty_submits_in_enclosing_interval=empty, matched_tegra_backend_record=True)


def check_distinct_client(folder, meta, left):
    # The session parser has already checked order, values and bus ownership.
    # Reject records that silently reuse the compositor or desktop owner.
    raw = session.read(folder / 'serial.log', meta['serial_sha256'], 16 << 20)
    tags, fields = session.interval(raw, meta)
    records = {tag[0]: data for tag, data in zip(tags[1:], fields)}
    owners = {int(records[k][2:]) for k in ('KWINBUS', 'SHELLBUS', 'LOGIN1')}
    for ids in session.user_processes(records['PS']).values():
        owners.update(ids)
    require(not owners.intersection(map(int, left['tasks'])))
    kwin = session.renderer_report.kwin(records['SUPPORT'])
    require(APPROVED.fullmatch(kwin['renderer']))


def check_runner_boot(log):
    # These are exact suffixes of startup rows already parsed by host.inspect.
    header = log.split(b'\n', 16)[:16]
    kernel, = [line for line in header if line.startswith(b'native-kernel-zstd library=')]
    mode, = [line for line in header if line.startswith(b'virtio-blk mode=')]
    base, = [line for line in header if line.startswith(b'virtio-blk backend=')]
    require(kernel.endswith(f' bzimage-bytes={KERNEL_BYTES} bzimage-sha256={KERNEL_SHA}'.encode()))
    require(b' bytes=3221225472 virtio_mmio.device=512@0xf0000000:5' in mode)
    require(base.endswith(b' original-sha256=' + BASE.encode()))


def verify(folder, app_pin, plasma_pin, interval_pin=None, binary_pin=None, *, backing=None):
    require(folder.is_dir() and not folder.is_symlink())
    require((interval_pin is None) == (binary_pin is None) and backing in (None, 'v1', 'v2'))
    require(interval_pin is not None or backing is None)
    a = host.parse(host.read(folder/'application.json', 32768, app_pin))
    host.keys(a, 'schema owner plasma_receipt_sha256 host_start_ns host_end_ns ext4_sha256 kernel '
                'module_sha256 before after trace environment_sha256 stderr_sha256')
    require(a['schema'] == 'p1-glx-control-queue-v1' and a['plasma_receipt_sha256'] == plasma_pin)
    require(a['ext4_sha256'] == BASE and a['kernel'] == K and a['module_sha256'] == MOD_SHA)
    meta = host.parse(host.read(folder/'receipt.json', 8192, plasma_pin))
    plasma = session.future(folder, plasma_pin)
    require(plasma['session_checks_passed'] and plasma['kwin_renderer'] == 'virgl_candidate')
    require(not any(plasma['statuses'].values()))
    if plasma['wayland_client_checked']:
        require(plasma['both_report_virgl'])
    require(type(a['owner']) is dict and set(a['owner']) == set(OWNER))
    require(all(type(a['owner'][k]) is type(meta[k]) and a['owner'][k] == meta[k] for k in OWNER))
    require(meta['host_boot_id'] != meta['guest_boot_id'])
    for k in ('host_boot_id', 'guest_boot_id'):
        require(uuid.UUID(meta[k]).int)
    host.integer(a['host_start_ns'])
    host.integer(a['host_end_ns'])
    require(a['host_start_ns'] < meta['start_monotonic_ns'] < meta['end_monotonic_ns'] < a['host_end_ns'])
    left, right = a['before'], a['after']
    require(snapshot(left, meta['guest_boot_id']) == snapshot(right, meta['guest_boot_id']))
    check_distinct_client(folder, meta, left)
    env = host.read(folder/'application.env', 16384, a['environment_sha256'])
    require(env.endswith(b'\n') and re.fullmatch(rb'[ -~\n]+', env))
    session.environment(env, left['pid'])
    require(b'DISPLAY' in env.splitlines() and not re.search(rb'(?m)^(?:LIBGL|LD_|GLX_|__GL|DRI_|MESA_|LP_)', env))
    require(session.read(folder/'application.stderr', a['stderr_sha256'], 1024) == b'')
    data = host.read(folder/'application.stdout', 1 << 20, right['stdout_sha256'])
    progress = app_output(data, left, right)
    events = host.read(folder/'control.trace', 2 << 20, a['trace']['sha256'])
    observed = trace_records(events, a['trace'], left, right)
    bound = None
    if interval_pin is not None:
        interval = host.parse(host.read(folder/'interval.json', 16384, interval_pin))
        argv = host.read(folder/'argv.nul', 16384, interval['identity']['argv_nul_sha256'])
        log = host.read(folder/'runner.log', host.MAX_BYTES, interval['right']['prefix_sha256'])
        report = host.inspect(interval, binary_pin, argv, log, meta,
                              backing=backing == 'v1', backing_v2=backing == 'v2')
        check_runner_boot(log)
        bound = nonempty_bound(report, interval, a, observed)
    return dict(schema='p1-glx-control-queue-analysis-v1', app_receipt_sha256=app_pin,
                plasma_receipt_sha256=plasma_pin, interval_sha256=interval_pin, binary_sha256=binary_pin,
                application='glxgears -info', client_api='GLX', stock_executable_sha256=MAPPED[EXE],
                kwin_and_glx_report_virgl=True, new_frame_reports=progress, **observed,
                enclosing_host_check=bound, native_wayland_client_proved=False,
                xwayland_peer_verified=False, specific_draw_verified=False, physical_session_verified=False,
                panel_update_verified=False, hardware_acceleration_confirmed=False)


def main():
    arg = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    arg.add_argument('folder', type=Path)
    arg.add_argument('--application-sha256', required=True)
    arg.add_argument('--plasma-receipt-sha256', required=True)
    arg.add_argument('--interval-sha256')
    arg.add_argument('--binary-sha256')
    arg.add_argument('--backing', choices=('v1', 'v2'))
    opt = arg.parse_args()
    try:
        answer = verify(opt.folder, opt.application_sha256, opt.plasma_receipt_sha256,
                        opt.interval_sha256, opt.binary_sha256, backing=opt.backing)
    except (ValueError, KeyError, TypeError, IndexError, OSError, RecursionError, OverflowError):
        raise SystemExit('Rejected. Unsupported, inconsistent or incomplete evidence.')
    print(json.dumps(answer, sort_keys=True, indent=2))


if __name__ == '__main__':
    main()
