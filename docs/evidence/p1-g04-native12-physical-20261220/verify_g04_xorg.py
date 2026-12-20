#!/usr/bin/env python3
"""Verify a private G04 Xorg milestone without reading a device or returning log text."""
import argparse
import json
from pathlib import Path
import re

import collect_g04_capture as capture
import verify_g04_prefix as boot
import verify_g04_readiness as ready
from verify_g04_prefix import check, digest

# Independent prefix captured after sha256sum, before Xorg dispatch.
SEALED = {
    'serial.log': (68196, 'd219394dd3bcff5be06ddc1b522edb18670eb43e64cc06238abbc029d8561bd4'),
    'runner.log': (2721945, 'd3dc9ca2c37528f22c7848702e87c166e776ab117f88818034ebca3f30a454e2'),
    'memory-samples.tsv': (10926, '07c3f815aa28200eea280f7424ca7d68d8deff772d43cd8d1a05247850fab184'),
}
ECHOES = {
    'setup': (795, '82e9d1823f0cd1fa3a00e55e2bef0a4079467286dffd15b426d16594ddb75f0c'),
    'start': (650, 'a584ca385728227738a9bd087b7eecdef63cc0b25d31a4e278576683fca593e8'),
    'status': (420, 'f02c44e4312d14db1b3aded5786a8c02c0b0c5c5ae081d4b21cb4de20e1db908'),
}
QUERY = b'\x1b[6n'
DISPATCH = (f'G02_XORG_START_DISPATCHED nonce={capture.NONCE} records={capture.X11} '
            'ready=false frame_claimed=false').encode()
READY = f'G02_STATUS_READY nonce={capture.NONCE}'.encode()
PHASES = ('manifests', 'dispatch', 'pending', 'ready')


def echo(raw, phase):
    # BusyBox line editing wraps long input with CR CR LF. Require a complete echo.
    stop = re.search(rb'(?<!\r)\r\n', raw)
    check(stop, 'incomplete echo')
    text = raw[:stop.start()].replace(b'\r\r\n', b'')
    check((len(text)+1, digest(text+b'\n')) == ECHOES[phase], 'wrong delivery echo')
    return raw[stop.end():]


def manifests(data):
    first = data[:66492]
    ready.completion(first, ready.verify_start(first))
    check(digest(first) == '3d1c3ebd702e8a2b1d26385be6849456c7cab2d6af181328eda1113b45ea41fe',
          'wrong readiness prefix')
    check(echo(data[66492:67359], 'setup') == b'G04_XORG_SEALED\r\n'+boot.PROMPT+QUERY,
          'missing setup or new prompt')
    check(echo(data[67359:68034], 'start') == b'', 'extra start text')
    check(data[68034:68196] == b''.join(r.encode()+b'\r\n' for r in capture.SEAL_ROWS),
          'manifest responses')
    check(digest(data[:68196]) == SEALED['serial.log'][1], 'different start bytes')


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
    check(not any(re.search(rb'[\r\n]|^G0[234]_|^P1GPU-|^/p1/diag-g02/|^/run/g04/', row)
                  for row in body), 'unexpected marker or partial line')
    # A decimal line can also be the exit status. Only a separate, exact ready
    # marker after displayfd and a live PID check can qualify the response.
    if is_ready:
        check(not any(re.fullmatch(rb'[0-9]+', x) for x in body[1:]), 'extra numeric status')
    return is_ready


def transcript(data, phase):
    check(phase in PHASES, 'unknown phase')
    manifests(data)
    tail = data[68196:]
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


def verify(path, phase):
    report = boot.verify(path)
    for name, (size, sha) in SEALED.items():
        limit = {'serial.log': 1 << 20, 'runner.log': 16 << 20, 'memory-samples.tsv': 128 << 10}[name]
        data = boot.read(path / name, limit)
        check(digest(data[:size]) == sha, 'different sealed run')
        if name == 'serial.log':
            check(digest(data) == report['serial']['sha256'], 'serial changed during check')
            polls = transcript(data, phase)
        elif name == 'runner.log':
            check(digest(data) == report['runner']['sha256'], 'runner changed during check')
    report.update(manifest_entries=6, supervisor_dispatched=phase != 'manifests',
                  completed_polls=polls, ready_marker=phase == 'ready',
                  authenticated_client_verified=False, frame_claimed=False)
    return report


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('snapshot', type=Path)
    parser.add_argument('phase', choices=PHASES)
    args = parser.parse_args()
    print(json.dumps(verify(args.snapshot, args.phase), indent=2))
