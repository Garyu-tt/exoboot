#!/usr/bin/env python3
"""Offline verification of the G12 one-shot readiness transcript. Never send input."""
import re

import g12_binding as binding
import collect_g12_capture as capture
import verify_g12_prefix as boot
from verify_g12_prefix import check, digest

ECHOES = {
    'readiness': (785, binding.PAYLOADS['readiness']),
    'setup': (799, binding.PAYLOADS['xsetup']),
    'start': (650, binding.PAYLOADS['xorg-start']),
    'status': binding.STATUS,
}
QUERY = b'\x1b[6n'
MOUNT = re.compile(r'\[ *[0-9]+\.[0-9]{6}\] EXT4-fs \(vda\): mounted filesystem '
                   r'8f40a6a7-43c6-40df-8fe1-000000000002 ro without journal\. Quota mode: none\.')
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


def echo(raw, phase):
    # BusyBox line editing wraps long input with CR CR LF. Require a complete echo.
    stop = re.search(rb'(?<!\r)\r\n', raw)
    check(stop, 'incomplete echo')
    text = raw[:stop.start()].replace(b'\r\r\n', b'')
    check((len(text)+1, digest(text+b'\n')) == ECHOES[phase], 'wrong delivery echo')
    return raw[stop.end():]


def after_prompt(serial, size):
    # A query may arrive after an otherwise complete first prompt.
    tail = serial[size:]
    return tail.removeprefix(QUERY) if serial[:size].endswith(boot.PROMPT) else tail


def verify_start(serial, prompt_size):
    boot.first_prompt(serial[:prompt_size])
    raw = echo(after_prompt(serial, prompt_size), 'readiness')
    rows = capture.lines(raw)
    check(rows[:11] == FIXTURE + [BEGIN, *capture.DEVICE_ROWS], 'guest startup sequence')
    check(rows[11:14] == ['output=card0-Virtual-1', 'connected', '1280x720'], 'guest connector')
    mounts = [row for row in rows if 'EXT4-fs (vda)' in row]
    check(len(mounts) == 1 and MOUNT.fullmatch(mounts[0]) and rows.index(mounts[0]) >= 14,
          'original RO mount')
    check([x for x in rows if x.startswith(('gpu=', 'block=', 'block_dev=', 'ro=', 'sectors=', 'card='))]
          == list(capture.DEVICE_ROWS), 'device rows')
    check(rows.count(BEGIN) == 1 and b'REFUSED' not in raw, 'refusal or duplicate')
    return rows


def pre_help(serial, prompt_size):
    rows = verify_start(serial, prompt_size)
    check(serial.count(boot.PROMPT) == 1 and b'G02_XORG_HELP' not in serial
          and [x for x in rows if re.match('(?:G0[23456789]|G10|G11|G12)_', x)] == [BEGIN], 'not pre-help')
    return rows


def completion(serial, rows):
    check(serial.count(boot.PROMPT) == 2 and
          serial.endswith((b'\n' + boot.PROMPT, b'\n' + boot.PROMPT + b'\x1b[6n')),
          'expected the prompt immediately after readiness')
    check([x for x in rows if x.startswith(('G02_', 'G03_', 'G04_', 'G05_', 'G06_', 'G07_', 'G08_', 'G09_', 'G10_', 'G11_', 'G12_'))] == [BEGIN, *STREAMS],
          'guest marker order')
    check(rows[-1] == END, 'unexpected text after completion')
    check([x for x in rows if x.startswith(('file=', 'tool='))] == list(capture.ELF_ROWS),
          'original ELF sequence')
    check(next(i for i, row in enumerate(rows) if MOUNT.fullmatch(row)) < rows.index(capture.ELF_ROWS[0]) and
          rows.index(capture.ELF_ROWS[-1]) < rows.index(STREAMS[0]), 'file verification order')
    return capture.verified_help(serial)


def completed(serial, sizes):
    if 'started' in sizes:
        pre_help(serial[:sizes['started']], sizes['prompt'])
    return completion(serial, verify_start(serial, sizes['prompt']))


def verify(path, config, started_only=False):
    stage = 'started' if started_only else 'readiness'
    report, serial, sizes = boot.snapshot(path, config, stage)
    if started_only:
        pre_help(serial, sizes['prompt'])
    else:
        report.update(xorg_help=completed(serial, sizes), original_files=6, help_status=0)
    report.update(readiness_started=True, validated_devices=6, original_ext4_ro=True,
                  readiness_complete_verified=not started_only, server_ready_claimed=False)
    return report


if __name__ == '__main__':
    raise SystemExit(boot.cli(__doc__, verify, '--started-only', action='store_true'))
