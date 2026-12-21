#!/usr/bin/env python3
"""Build a sealed continuation after the one recorded G03 transport-parent refusal."""
import sys
from make_g03_phase import build

PROBE_SERIAL = 'ced4f255c8dc236b23747d1fdb0d04cdd209c6717e89ac4df286bab87b6d1f48'
PARENT = '/sys/devices/virtio-mmio-cmdline/virtio-mmio.1'
RECORDS = [
    'G03_CARD_BEGIN',
    '/sys/class/drm/card0/device => ' + PARENT,
    '/sys/class/drm/card0/device/virtio1 => ' + PARENT + '/virtio1',
    '/sys/bus/virtio/devices/virtio1 => ' + PARENT + '/virtio1',
    '/sys/class/drm/card0/device/virtio1/driver => /sys/bus/virtio/drivers/virtio_gpu',
    '/sys/class/drm/renderD128/device => ' + PARENT,
    'G03_CARD_END',
]
# Guest script source line numbers are specific to SHA-256 5b920ef0...
# Resume after the validated UUID record. Keep the original refusal and device
# report intact. Revalidate live block and GPU identity before the first mount.
PAYLOAD = r"""(B=/bin/busybox; D=/run/p1-g02-original-xorg-01; A=$D/resume-01; F=$A/card.sh; P=/p1/diag-g02/readiness.sh; set -C; umask 077; h=$($B sha256sum "$D/identity.txt" "$D/result.txt" "$D/devices.txt" "$D/blkid.txt" "$P"|$B sha256sum); [ "$h" = "76d5a4a2c15d5401957cd22923f9fa2fe9fffa6da4f1f06f1028dbb4061f55f5  -" ] && $B mkdir "$A" && $B sed '1,4d;25,33d;43d;49,52d;83d;93s@)" =@)/virtio1" =@;s/result[.]txt/result.resume.txt/g;s/devices[.]txt/devices.resume.txt/g' "$P" >"$F" && printf '4648ed56162920317f14fa8833b5bad2a411e5f40c3ca20bd9f7737f41c0977c  %s\n' "$F" | $B sha256sum -c - && printf 'G03_CARD_%s\n' RESUME && $B sh "$F" 07bb8ffa632a4356a37262f90aea9920; echo G03_CARD_RC=$?)"""


def sender():
    raw = build('card-continue', PAYLOAD, RECORDS, ['card-probe'])
    anchor = b'[ "$phase" = card-continue ]'
    if raw.count(anchor) != 1:
        raise ValueError('missing phase barrier')
    return raw.replace(anchor, b'[ "$expected" = ' + PROBE_SERIAL.encode() +
                       b' ] || fail unexpected_probe_prefix\n' + anchor)


if __name__ == '__main__':
    sys.stdout.buffer.write(sender())
