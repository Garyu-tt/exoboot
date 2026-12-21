#!/usr/bin/env python3
"""Offline construction only. Preserve all deployed freshness, identity and FIFO checks."""
from pathlib import Path
import hashlib
import re
import shlex

HERE = Path(__file__).resolve().parent
SENDER = '90537e28e8acc5ac4f7202fd65f6b928e3ba6937559efd673c67562ce0113635'
NONCE = '07bb8ffa632a4356a37262f90aea9920'
RECORD = '/run/p1-g02-original-xorg-01'
REFUSED = 'G02_GUEST_READINESS_REFUSED reason=card_device records=' + RECORD
BEGIN = 'G02_GUEST_READINESS_BEGIN nonce=' + NONCE + ' records=' + RECORD
CARD = ('(B=/bin/busybox; D=' + RECORD + '; C=/sys/class/drm/card0; '
        'printf "G03_CARD_%s\\n" BEGIN; '
        '$B cat "$D/result.txt" "$D/devices.txt" "$D/blkid.txt"; '
        'for p in "$C" "$C/device" "$C/device/driver" "$C/device"/virtio* '
        '"/sys/bus/virtio/devices/virtio1" "$C/device/virtio1/driver" '
        '/sys/class/drm/renderD128/device; do printf "%s => " "$p"; $B readlink -f "$p"; done; '
        '$B cat "$C/dev" "$C/device/uevent" "$C/device/virtio1/device" "$C"-*/status '
        '/sys/class/tty/tty0/active /sys/class/block/vda/ro; '
        '$B stat -c "%t:%T" /dev/dri/card0; $B sha256sum "$D/identity.txt" "$D/result.txt" '
        '"$D/devices.txt" "$D/blkid.txt" /p1/diag-g02/readiness.sh; '
        'printf "G03_CARD_%s\\n" END)')


def sha(data):
    return hashlib.sha256(data).hexdigest()


def build(phase, payload, markers, previous):
    raw = (HERE / 'g03-send-once.sh').read_bytes()
    if sha(raw) != SENDER:
        raise ValueError('original sender seal')
    if not re.fullmatch('card-[a-z0-9-]+', phase):
        raise ValueError('phase')
    if not re.fullmatch('[ -~]{1,1023}', payload):
        raise ValueError('single bounded line')
    src = raw.decode('ascii')
    pre = src[:src.index('case "$phase" in')]
    post = src[src.index('A=$S/$phase-delivery-once'):]
    checks = [
        f'[ "$phase" = {phase} ] || fail phase',
        '[ "$(sha "$F/g03-send-once.sh")" = ' + SENDER + ' ] || fail original_sender',
    ]
    for prior in ['readiness', *previous]:
        if not re.fullmatch('readiness|card-[a-z0-9-]+', prior):
            raise ValueError('predecessor')
        checks.append(f'[ "$("$B" cat "$S/{prior}-delivery-once/writer.status")" = 0 ] || fail previous')
    for line in [BEGIN, REFUSED, *markers]:
        if not re.fullmatch('[ -~]+', line):
            raise ValueError('marker')
        checks.append('''"$B" awk -v line=''' + shlex.quote(line) +
                      r""" '{sub(/\r+$/,"");if($0==line)n++}END{exit(n!=1)}' "$S/serial.log" || fail missing_record""")
    checks.append('payload=' + shlex.quote(payload))
    return (pre + '\n'.join(checks) + '\n' + post).encode('ascii')


if __name__ == '__main__':
    import sys
    sys.stdout.buffer.write(build('card-probe', CARD, [], []))
