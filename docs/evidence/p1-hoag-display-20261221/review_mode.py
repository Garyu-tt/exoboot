#!/usr/bin/env python3
"""Read the G09 READY prefixes offline. Do not select or set a video mode."""
from hashlib import sha256
import argparse
import json
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent
READY = 'd845028866d5cf1fe32fc7465f6c188b864af06b32ce55b3b33fc27977128373'


def need(test, message):
    if not test:
        raise ValueError(message)


def digest(data):
    return sha256(data).hexdigest()


def read(path, size, expected):
    need(path.is_file() and not path.is_symlink() and path.stat().st_size == size, path.name)
    data = path.read_bytes()
    need(len(data) == size and digest(data) == expected, path.name)
    return data


def one(data, prefix, offset, pattern):
    rows = [r for r in data.splitlines(keepends=True) if r.startswith(prefix)]
    need(len(rows) == 1 and data.index(rows[0]) == offset, 'ambiguous or missing record')
    m = re.fullmatch(pattern, rows[0])
    need(m, 'malformed record')
    return list(map(int, m.groups())), digest(rows[0])


def fits(extent, active):
    # The current-mode adapter requests a zero-offset 1:1 plane.
    return (len(extent) == len(active) == 2 and
            all(type(n) is int and n > 0 for n in (*extent, *active)) and
            all(n <= limit for n, limit in zip(extent, active)))


def review(directory):
    proof = json.loads(read(directory / 'snapshot.json', 1747, READY))

    def saved(name):
        item = proof['files'][name]
        return read(directory / name, item['size'], item['sha256'])

    serial, runner = saved('serial.log'), saved('runner.log')
    mode, mode_sha = one(serial, b'Demo Mode:', 85,
                         rb'Demo Mode: (\d+) x (\d+) @ (\d+)\n')
    opened, open_sha = one(runner, b'native-presenter open ', 1673,
        rb'native-presenter open native=(\d+)x(\d+) guest=(\d+)x(\d+) rotation=(\d+) '
        rb'vendor=NVIDIA Corporation renderer=NVIDIA Tegra X1 \(rev B\) \(nvgpu\)/integrated '
        rb'cpu_upload=0 readback=0\n')
    cursor, _ = one(runner, b'native-presenter import resource=5 ', 4833717,
                    rb'native-presenter import resource=5 texture=3 size=(\d+)x(\d+) format=2 flags=1\n')
    scanout, _ = one(runner, b'native-presenter import resource=4 ', 5006371,
                     rb'native-presenter import resource=4 texture=2 size=(\d+)x(\d+) format=1 flags=0\n')
    need(mode == [720, 1280, 60] and opened == [720, 1280, 1280, 720, 90], 'G09 mode')
    need(cursor == [64, 64] and scanout == opened[2:4], 'G09 sizes')
    active = mode[:2]
    old = json.loads((HERE / 'display.json').read_bytes())
    wanted = [old['native_width'], old['native_height']]
    delta = old['relative_clockwise']
    need(wanted == scanout and delta == 270 and (delta + opened[4]) % 360 == 0, 'request')
    need(fits(opened[:2], active) and not fits(wanted, active), 'mode comparison')
    return dict(schema='hoag-g09-mode-review-v1', snapshot_sha256=READY,
                source_utc=proof['observed_utc'], drm_mode_sha256=mode_sha,
                presenter_open_sha256=open_sha, crtc_at_open=active, mode_hz=mode[2],
                guest=scanout, cursor_source=cursor, egl_at_open=opened[:2],
                presenter_clockwise=opened[4], virtual_delta_clockwise=delta,
                virtual_target_clockwise=(opened[4]+delta) % 360,
                rejected_direct_window=wanted, excess_width=wanted[0]-active[0],
                uncovered_height=active[1]-wanted[1], direct_window_fits=False,
                measured_plane_transform=None, paired_panel_orientation=None,
                live_changed=False, launch_authorized=False)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('ready_directory', type=Path)
    print(json.dumps(review(cli.parse_args().ready_directory), indent=2, sort_keys=True))
