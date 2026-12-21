#!/usr/bin/env python3
"""Offline verification of the G04 one-shot readiness transcript. Never send input."""
import argparse
import json
from pathlib import Path

import collect_g04_capture as capture
import verify_g04_prefix as boot
from verify_g04_prefix import check, digest

# These independent prefixes were taken before the Xorg help streams.
PREFIXES = {
    'serial.log': (58289, 'd041abdeceda6f11adcd82effe7d04eb19efee53c787cbd8b4525077a41fe784'),
    'runner.log': (1772242, 'bfeef613f08d2cf802b65e80d6bce29103389a030f6a39dac22d216a38b5db63'),
    'memory-samples.tsv': (7481, '69e7eebc058a3d2e77904bb0e8e22ccc381d4c829141d36b5802852379b6ab62'),
}
PROMPT_SHA = 'd70ac6d4eb5d7f31f9af2e5a57f8df8d39c707b813f352eabd54b6e9454aba89'
PAYLOAD_SHA = 'c9e37951b858c2832830ef71b0c7157b53fefb84779083977049c1e4b05cb191'
MOUNT = ('[  284.381672] EXT4-fs (vda): mounted filesystem '
         '8f40a6a7-43c6-40df-8fe1-000000000002 ro without journal. Quota mode: none.')
DETAILS = f' nonce={capture.NONCE} records={capture.GUEST_ROOT}'
BEGIN = 'G02_GUEST_READINESS_BEGIN' + DETAILS
END = ('G02_GUEST_READINESS_COMPLETE' + DETAILS +
       ' server_started=false frame_claimed=false original_root_writable=false')
FIXTURE = ['/init: OK', '/bin/busybox: OK', '/p1/gpu-modules/virtio_dma_buf.ko: OK',
           '/p1/gpu-modules/virtio-gpu.ko: OK']
STREAMS = ['G02_XORG_HELP_STREAM stream=stdout bytes=0',
           'G02_XORG_HELP_STREAM_END stream=stdout',
           'G02_XORG_HELP_STREAM stream=stderr bytes=6666',
           'G02_XORG_HELP_STREAM_END stream=stderr',
           'G02_XORG_HELP_STATUS status=0 timeout_guest_seconds=60', END]


def verify_start(serial):
    prefix = serial[:54364]
    check(digest(prefix) == PROMPT_SHA, 'first prompt prefix')
    boot.first_prompt(prefix)
    echo = serial[54364:55180].replace(b'\r\r\n', b'').replace(b'\r\n', b'\n')
    check(len(echo) == 785 and digest(echo) == PAYLOAD_SHA, 'echo differs from approved payload')
    rows = capture.lines(serial[55180:])
    check(rows[:11] == FIXTURE + [BEGIN, *capture.DEVICE_ROWS], 'guest startup sequence')
    check(rows.count(MOUNT) == 1 and rows.index(MOUNT) >= 11, 'original RO mount')
    check([x for x in rows if x.startswith(('gpu=', 'block=', 'block_dev=', 'ro=', 'sectors=', 'card='))]
          == list(capture.DEVICE_ROWS), 'device rows')
    check(rows.count(BEGIN) == 1 and not any('REFUSED' in x for x in rows), 'refusal or duplicate')
    return rows


def completion(serial, rows):
    check(serial.count(boot.PROMPT) == 2 and
          serial.endswith((b'\n' + boot.PROMPT, b'\n' + boot.PROMPT + b'\x1b[6n')),
          'expected the prompt immediately after readiness')
    check([x for x in rows if x.startswith(('G02_', 'G03_', 'G04_'))] == [BEGIN, *STREAMS],
          'guest marker order')
    check(rows[-1] == END, 'unexpected text after completion')
    check([x for x in rows if x.startswith(('file=', 'tool='))] == list(capture.ELF_ROWS),
          'original ELF sequence')
    check(rows.index(MOUNT) < rows.index(capture.ELF_ROWS[0]) and
          rows.index(capture.ELF_ROWS[-1]) < rows.index(STREAMS[0]), 'file verification order')
    return capture.verified_help(serial)


def verify(path, started_only=False):
    report = boot.verify(path)
    serial = None
    for name, (size, sha) in PREFIXES.items():
        limit = {'serial.log': 1 << 20, 'runner.log': 16 << 20, 'memory-samples.tsv': 128 << 10}[name]
        data = boot.read(path / name, limit)
        check(digest(data[:size]) == sha, 'different pre-help prefix')
        if name == 'serial.log':
            check(digest(data) == report['serial']['sha256'], 'serial changed during check')
            serial = data
    rows = verify_start(serial)
    report.update(readiness_started=True, validated_devices=6, original_ext4_ro=True,
                  readiness_complete_verified=False, server_ready_claimed=False, frame_claimed=False)
    if not started_only:
        report['xorg_help'] = completion(serial, rows)
        report.update(readiness_complete_verified=True, original_files=6, help_status=0)
    return report


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('snapshot', type=Path)
    parser.add_argument('--started-only', action='store_true')
    args = parser.parse_args()
    print(json.dumps(verify(args.snapshot, args.started_only), indent=2))
