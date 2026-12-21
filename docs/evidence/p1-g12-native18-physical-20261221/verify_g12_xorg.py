#!/usr/bin/env python3
"""Verify a private G12 Xorg milestone without reading a device or returning log text."""
import re

import collect_g12_capture as capture
import verify_g12_prefix as boot
import verify_g12_readiness as ready
from verify_g12_prefix import check
from verify_g12_readiness import ECHOES, QUERY, echo

DISPATCH = (f'G02_XORG_START_DISPATCHED nonce={capture.NONCE} records={capture.X11} '
            'ready=false frame_claimed=false').encode()
READY = f'G02_STATUS_READY nonce={capture.NONCE}'.encode()
PHASES = ('manifests', 'dispatch', 'pending', 'ready')


def manifests(data, sizes):
    size = sizes['readiness']
    ready.completed(data[:size], sizes)
    setup = echo(ready.after_prompt(data, size), 'setup')
    seal = b'G12_XORG_SEALED\r\n' + boot.PROMPT
    check(setup.startswith(seal), 'missing setup or new prompt')
    start = echo(setup[len(seal):].removeprefix(QUERY), 'start')
    rows = b''.join(r.encode()+b'\r\n' for r in capture.SEAL_ROWS)
    check(start.startswith(rows), 'manifest responses')
    tail = start[len(rows):]
    if 'manifests' in sizes:
        check(len(data)-len(tail) == sizes['manifests'], 'manifest checkpoint')
    return tail


def response(raw):
    """Classify a completed status response only. No raw fields escape this function."""
    rows = raw.split(b'\r\n')
    check(len(rows) >= 3 and rows[0] == b'G02_STATUS_BEGIN'
          and rows[-2:] == [b'G02_STATUS_END', b''], 'incomplete status')
    body = rows[1:-2]
    is_ready = bool(body) and body[-1] == READY
    if is_ready:
        body.pop()
        check(body and re.fullmatch(rb'0|[1-9][0-9]{0,4}', body[0])
              and int(body[0]) <= 65535, 'missing display number')
    check(not any(re.search(rb'[\r\n]|^(?:G0[23456789]|G10|G11|G12)_|^P1GPU-|^/p1/diag-g02/|^/run/(?:g0[3456789]|g10|g11|g12)/', row)
                  for row in body), 'unexpected marker or partial line')
    # A decimal line can also be the exit status. Only a separate, exact ready
    # marker after displayfd and a live PID check can qualify the response.
    if is_ready:
        check(not any(re.fullmatch(rb'[0-9]+', x) for x in body[1:]), 'extra numeric status')
    return is_ready


def transcript(data, phase, sizes):
    check(phase in PHASES, 'unknown phase')
    tail = manifests(data, sizes)
    if phase == 'manifests':
        check(not tail, 'expected exact manifests snapshot')
        return 0
    check(tail.startswith(DISPATCH+b'\r\n'+boot.PROMPT), 'no dispatch with prompt')
    parts = tail.split(boot.PROMPT)
    check(parts[-1] in (b'', QUERY), 'no final prompt')
    polls = parts[1:-1]
    check(bool(polls) == (phase in ('pending', 'ready')), 'wrong status count')
    seen = False
    for part in polls:
        check(not seen, 'extra input after ready')
        seen = response(echo(part.removeprefix(QUERY), 'status'))
    check(seen == (phase == 'ready'), 'status differs')
    return len(polls)


def verify(path, config, phase):
    report, data, sizes = boot.snapshot(path, config, phase)
    polls = transcript(data, phase, sizes)
    report.update(manifest_entries=6, supervisor_dispatched=phase != 'manifests',
                  completed_polls=polls, ready_marker=phase == 'ready',
                  authenticated_client_verified=False)
    return report


if __name__ == '__main__':
    raise SystemExit(boot.cli(__doc__, verify, 'phase', choices=PHASES))
