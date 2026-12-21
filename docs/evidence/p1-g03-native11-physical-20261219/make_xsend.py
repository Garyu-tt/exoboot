#!/usr/bin/env python3
"""Offline only. Build one phase for manual review. Does not stage or send."""
import argparse
from pathlib import Path
import sys
import make_xresume
from make_g03_phase import build, NONCE, RECORD
from make_card_continuation import RECORDS

RESUME_PREFIX = '5480c6b8d75a31c46ada5685ba18eec1592897e72573facc58ff56ab25976f8d'
READY = (f'G02_GUEST_READINESS_COMPLETE nonce={NONCE} records={RECORD} '
         'server_started=false frame_claimed=false original_root_writable=false')
START = (f'G02_XORG_START_DISPATCHED nonce={NONCE} records={RECORD}/root/run/g02-x11-01 '
         'ready=false frame_claimed=false')
STEPS = [
    ('card-xprep', 'xprep', 'G03_XORG_PREPARED'),
    ('card-xseal', 'xseal', 'G03_XORG_SEALED'),
    ('card-xstart', 'xorg-start', START),
    ('card-xclients', 'clients', None),
]


def sender(target, image):
    files = make_xresume.build(image)
    prior = ['card-probe', 'card-continue']
    marks = RECORDS + [RECORD + '/resume-01/card.sh: OK', 'G03_CARD_RESUME',
                       'file=/usr/lib/xorg/Xorg bytes=2535552 sha256='
                       'f90b527b655f1cd38311e42360e3131d6b034ddac14129427063a9f1c1c6a705',
                       'G02_XORG_HELP_STATUS status=0 timeout_guest_seconds=60',
                       READY, 'G03_CARD_RC=0']
    for phase, name, acknowledgement in STEPS:
        if phase == target:
            break
        if name != 'xorg-start':
            prior.append(phase)
        marks.append(acknowledgement)
    else:
        raise ValueError('unknown phase')
    if name == 'clients':
        marks.append('G02_STATUS_READY nonce=' + NONCE)
    payload = files[name + '.txt']
    raw = build(phase, payload.removesuffix('\n'), marks, prior).decode('ascii')
    # Preserve the original, exclusive attempt namespaces for the real
    # start and client actions. The unchanged status and capture controls
    # consume these acknowledgements and directories.
    anchor = 'A=$S/$phase-delivery-once'
    guards = [
        '[ "$("$B" head -c 57412 "$S/serial.log" | "$B" sha256sum)" = "' +
        RESUME_PREFIX + '  -" ] || fail resume_prefix',
        '''"$B" awk '/^G02_GUEST_READINESS_REFUSED/{n++}
        /^G02_XORG_(REFUSED|EXIT)|^G02_XMESSAGE_EXIT/{bad=1}
        END{exit(n!=1 || bad)}' "$S/serial.log" || fail changed_state''',
    ]
    if name == 'clients':
        guards.append('[ "$("$B" cat "$S/xorg-start-delivery-once/writer.status")" = 0 ] || fail start_writer')
    else:
        guards.append('[ ! -e "$S/xorg-start-delivery-once" ] || fail already_started')
    guards.append('[ ! -e "$S/clients-delivery-once" ] || fail already_dispatched')
    guards.append('A=$S/' + name + '-delivery-once' if name in ('xorg-start', 'clients') else anchor)
    if raw.count(anchor) != 1 or len(payload.encode('ascii')) > 800:
        raise ValueError('sender layout or guest length')
    return raw.replace(anchor, '\n'.join(guards)).encode('ascii')


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('cpio', type=Path)
    ap.add_argument('target', choices=[s[0] for s in STEPS])
    args = ap.parse_args()
    sys.stdout.buffer.write(sender(args.target, args.cpio.read_bytes()))
