#!/usr/bin/env python3
"""Replay the second pending G07 status from one independently pinned snapshot."""
import argparse
import json
import re
import verify_physical_g07 as sealed
from verify_physical_g07 import check

PREFIX = b'==> ' + sealed.server.capture.X11.encode('ascii') + b'/Xorg.'
LOG = PREFIX + b'log <=='
ERR = PREFIX + b'stderr <=='
DISK = b'Failed to create /root/.cache for shader cache (Read-only file system)---disabling.'
BEGIN = b'\r\nG02_STATUS_BEGIN\r\n'
END = b'\r\nG02_STATUS_END\r\n'
EXPECTED = (
    b'(II) modeset(0): Output Virtual-1 connected',
    b'(II) modeset(0): Using exact sizes for initial modes',
    b'(II) modeset(0): Output Virtual-1 using initial mode 1280x720 +0+0',
    b'(==) modeset(0): Using gamma correction (1.0, 1.0, 1.0)',
    b'(==) modeset(0): DPI set to (96, 96)',
    b'(II) Loading sub module "fb"',
    b'(II) LoadModule: "fb"',
    b'(II) Module "fb" already built-in',
)


def classify(data):
    # The caller independently verifies the echo, poll order, prompt and nonce.
    check(data.count(BEGIN) == data.count(END) == 2, 'second status required')
    segment = data.rsplit(BEGIN, 1)[1]
    check(segment.count(END) == 1, 'completion')
    body = segment.split(END)[0].split(b'\r\n')
    check(len(body) >= 34 and body[0] == LOG and body[31:33] == [b'', ERR]
          and body.count(LOG) == body.count(ERR) == 1 and not any(
              re.fullmatch(rb'[0-9]+', s) or s.startswith(b'G02_') for s in body), 'log boundaries')
    rows = []
    times = []
    for line in body[1:31]:
        m = re.fullmatch(rb'\[ *([0-9]{1,8})\.([0-9]{3})\] ([ -~]+)', line)
        check(m is not None, 'Xorg timestamp')
        times.append(int(m[1])*1000 + int(m[2]))
        rows.append(m[3])
    check(times == sorted(times), 'Xorg timestamps reversed')
    check(tuple(rows[-8:]) == EXPECTED and all(
        re.fullmatch(rb'\(II\) modeset\(0\): Modeline "[0-9]{2,5}x[0-9]{2,5}"x[0-9]{1,3}\.[0-9]'
                     rb' +[0-9]{1,4}\.[0-9]{2}(?: +[0-9]{1,5}){8} [-+]hsync [-+]vsync'
                     rb' \([0-9]{1,4}\.[0-9] kHz e\)', s)
        for s in rows[:-8]), 'mode prefix or selection')
    check(body[33:].count(DISK) == 1, 'cache warning')
    return dict(modelines=22, output='Virtual-1', connected=True, initial_width=1280,
                initial_height=720, offset=[0, 0], dpi=[96, 96], fb_built_in=True,
                disk_shader_cache_warning=True, connected_log_ms=times[-8],
                selected_log_ms=times[-6], last_log_ms=times[-1])


def review(reader, token, pin):
    report = reader.verify('pending', token, pin)
    check(report['completed_polls'] == 2 and report['ready_marker'] is False, 'phase')
    logs, meta, _, _ = reader.snapshot(token, pin)
    check(meta['snapshot_sha256'] == pin and sealed.sha(logs['serial.log']) == report['serial']['sha256'],
          'snapshot mismatch')
    return dict(**report, xorg_log=classify(logs['serial.log']), panel_observed=False)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    sealed.add_pins(cli)
    cli.add_argument('proof')
    cli.add_argument('sha256')
    args = cli.parse_args()
    try:
        answer = review(sealed.Reader(args.pins, args.pins_sha256), args.proof, args.sha256)
    except sealed.ERRORS:
        print(json.dumps({'verified':False}))
        raise SystemExit(2)
    print(json.dumps(answer, indent=2))
