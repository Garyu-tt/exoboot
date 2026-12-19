#!/usr/bin/env python3
"""Classify original KWin and optionally Wayland eglinfo output. Offline, no host claims."""
import argparse
import hashlib
import json
from pathlib import Path
import re


def lines(buf):
    if len(buf) > 1024*1024 or not buf.endswith(b'\n') or b'\0' in buf:
        raise ValueError('incomplete or oversized report')
    return buf.decode('utf-8').replace('\r\n', '\n').split('\n')


def one(rows, label):
    values = [line[len(label):] for line in rows if line.startswith(label)]
    if len(values) != 1 or not re.fullmatch(r'[ -~]{1,256}', values[0]):
        raise ValueError('missing or ambiguous field ' + label.strip())
    return values[0].strip()


def renderer(value):
    virgl = bool(re.match(r'^(?:Mesa )?virgl(?:\s|\(|$)', value, re.I))
    if re.search(r'llvmpipe|softpipe|swrast|lavapipe|software rasterizer|swiftshader', value, re.I):
        return 'virgl_with_software_backend' if virgl else 'software'
    return 'virgl_candidate' if virgl else 'unclassified'


def kwin(buf):
    rows = lines(buf)
    if rows[0] != 'KWin Support Information:' or rows.count(rows[0]) != 1:
        raise ValueError('expected one raw KWin support report')
    if '\nOutput backend\n==============\nName: DRM\nActive: true\n' not in '\n'.join(rows):
        raise ValueError('no active DRM output backend')
    if (rows.count('Compositing is active') != 1 or one(rows, 'Compositing Type: ') != 'OpenGL'
            or one(rows, 'OpenGL platform interface: ') != 'EGL'
            or one(rows, 'Operation Mode: ') not in ('Wayland', 'Xwayland')):
        raise ValueError('missing active KWin Wayland/Xwayland OpenGL EGL context')
    name = one(rows, 'OpenGL renderer string: ')
    return {'sha256': hashlib.sha256(buf).hexdigest(), 'renderer': name,
            'classification': renderer(name), 'vendor': one(rows, 'OpenGL vendor string: '),
            'version': one(rows, 'KWin version: '), 'mesa': one(rows, 'Mesa version: ')}


def wayland(buf):
    rows = lines(buf)
    if [row for row in rows if row.endswith(' platform:')] != ['Wayland platform:']:
        raise ValueError('expected Wayland-only eglinfo -B -p wayland')
    rows = rows[rows.index('Wayland platform:')+1:]
    profiles = {}
    for label in ('OpenGL core profile', 'OpenGL compatibility profile', 'OpenGL ES profile'):
        key = label + ' renderer: '
        if any(row.startswith(key) for row in rows):
            name = one(rows, key)
            profiles[label] = {'renderer': name, 'classification': renderer(name)}
    if not profiles:
        raise ValueError('no Wayland application renderer')
    return {'sha256': hashlib.sha256(buf).hexdigest(), 'profiles': profiles,
            'vendor': one(rows, 'EGL vendor string: ')}


def report(kwin_data, client_data=None):
    compositor = kwin(kwin_data)
    client = wayland(client_data) if client_data is not None else None
    agrees = (client is not None and compositor['classification'] == 'virgl_candidate'
              and all(p['classification'] == 'virgl_candidate' for p in client['profiles'].values()))
    return dict(kwin=compositor, wayland_client=client, both_report_virgl=agrees,
                physical_session_verified=False, hardware_acceleration_confirmed=False)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('kwin', type=Path)
    parser.add_argument('--wayland', type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(report(args.kwin.read_bytes(), args.wayland.read_bytes()
                                if args.wayland else None), indent=2))
    except (OSError, ValueError) as error:
        raise SystemExit(str(error))
