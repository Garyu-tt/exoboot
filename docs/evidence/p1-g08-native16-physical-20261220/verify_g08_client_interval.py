#!/usr/bin/env python3
"""Replay local G08 ready, clients, post-client boundary and later resource observations."""
import argparse
import json
from pathlib import Path
import re

import verify_g08_xorg as xorg
from verify_g08_prefix import check, digest
from g08_templates import pure_helpers

boot, capture = xorg.boot, xorg.capture
CLIENTS = (576, boot.binding.PAYLOADS['clients'])
SEALS = b''.join(x.encode()+b'\r\n' for x in capture.SEAL_ROWS)
PROMPT = boot.PROMPT+xorg.QUERY
FRAME, IMPORT, KINDS = pure_helpers('collect_g04_capture.py', ('FRAME', 'IMPORT', 'KINDS'),
                                    dict(re=re))
STAGES = ('ready', 'clients', 'boundary', 'resource')


def clients(serial, ready, display):
    """The continuation starts at a verified Xorg ready prompt. No guest text is returned."""
    check(serial.startswith(ready), 'changed ready response')
    tail = xorg.ready.after_prompt(serial, len(ready))
    end = re.search(rb'(?<!\r)\r\n', tail)
    check(end, 'incomplete clients echo')
    command = tail[:end.start()].replace(b'\r\r\n', b'')+b'\n'
    check((len(command), digest(command)) == CLIENTS, 'clients echo differs')
    result = tail[end.end():]
    check(result.startswith(SEALS), 'clients manifest sequence')
    marker, sep, after = result[len(SEALS):].partition(b'\r\n')
    check(sep and marker.startswith(b'G02_XORG_CLIENT_DISPATCHED ') and PROMPT.startswith(after),
          'incomplete or unexpected clients response')
    proof = capture.guest_evidence(serial)
    check(proof['display'] == display, 'display changed since ready')
    return dict(display=display, vt=proof['vt'], authenticated_xdpyinfo_status=proof['xdpyinfo_status'],
                xmessage_supervisor_dispatched=True, xmessage_execution_verified=False)


def before_request(data):
    """Check all complete pre-request frames. Never let a split row cross the boundary."""
    check(data.endswith(b'\n'), 'select a complete runner prefix')
    count = dict(resource=0, cursor=0, clear=0)
    frame = producer = consumer = resource = 0
    imported = set()
    configured = False
    for line in capture.lines(data):
        if line.startswith('native-presenter capture='):
            # boot.load already checked the exact configured line, owner and count.
            check(not configured and line.startswith('native-presenter capture=configured '),
                  'capture already started')
            configured = True
        elif line.startswith('native-presenter import '):
            m = IMPORT.fullmatch(line)
            check(configured and m, 'import')
            rid, tex, w, h, fmt, flags = map(int, m.groups())
            check(0 < rid <= capture.U32 and 0 < tex <= capture.U32 and 0 < w <= 16384
                  and 0 < h <= 16384 and 0 < fmt <= capture.U32 and flags <= capture.U32,
                  'import fields')
            imported.add(rid)
        elif line.startswith('native-presenter frame'):
            m = FRAME.fullmatch(line)
            check(configured and m, 'frame format')
            n, p, c, rid, cursor, readback = map(int, m.groups()[:6])
            kind, cause = m.group(7, 8)
            check(n == frame+1 and producer < p <= c and consumer <= c and capture.uint(c)
                  and rid <= capture.U32 and cursor <= capture.U32 and not readback
                  and KINDS[cause] == kind, 'presenter sequence')
            count[kind] += 1
            check(tuple(map(int, m.group(9, 10, 11))) == tuple(count.values()), 'class counters')
            if kind == 'resource':
                check(rid in imported, 'resource without import')
                resource = p
            if cause == 'reset':
                imported.clear()
            frame, producer, consumer = n, p, c
    check(configured and producer, 'missing presenter baseline')
    return dict(frame=frame, producer=producer, last_resource_producer=resource)


def collection(directory, publication, pins, previous, baseline, ready, display):
    check(directory.is_dir() and not directory.is_symlink(), 'collection source')
    data = {n: boot.read(directory/n, limit)
            for n, limit in {**capture.STATIC_CAPTURE, **capture.LOGS}.items()}
    for n, limit in capture.STATIC_CAPTURE.items():
        check(boot.read(directory/(n+'.after'), limit) == data[n], 'changed capture')
    for n in capture.LOGS:
        check(data[n].startswith(previous[n]), 'capture fork')
    clients(data['serial.log'], ready, display)
    check(data['runner.log'].endswith(b'\n'), 'incomplete collection runner log')
    check(data['preclient-producer.txt'] == f'{baseline}\n'.encode(), 'different baseline')
    capture.check_publication(boot.read(publication, 4096), data)
    result = capture.validate_g08(data['frame.json'], data['frame.ppm'], data['runner.log'],
                                  data['serial.log'], data['capture-request.txt'],
                                  data['capture-status.txt'], data['preclient-producer.txt'], pins)
    return dict(binding_sha256=boot.binding.binding_sha(pins),
                validation_sha256=digest(json.dumps(result, sort_keys=True).encode()),
                capture_producer=result['frame']['producer'], ppm_sha256=result['ppm_sha256'],
                requested_after_frame=result['frame']['requested_after_frame'],
                publication_hashes_checked=True)


def verify(config, snapshots, collected=None, publication=None):
    """Each path is an independently retained observation, in acquisition order."""
    check(1 <= len(snapshots) <= len(STAGES) and (collected is None) == (publication is None)
          and (collected is None or len(snapshots) == len(STAGES)), 'stage selection')
    cfg = boot.configuration(config)
    base, ready, sizes = boot.snapshot(snapshots[0], config, 'ready')
    xorg.transcript(ready, 'ready', sizes)
    display = int(ready.rsplit(b'\r\nG02_STATUS_BEGIN\r\n', 1)[1].split(b'\r\n', 1)[0])
    report = dict(owner_sha256=boot.owner(cfg), observations={}, display=display,
                  snapshot_atomic=False, live_owner_checked=False, physical_panel_observed=False,
                  guest_3d_confirmed=False, visual_content_reviewed=False)
    previous = {}
    finished = None
    for key, path in zip(STAGES, snapshots):
        logs, meta, start, end = boot.load(path, cfg)
        check(path.parent == snapshots[0].parent and (finished is None or finished < start)
              and all(logs[n].startswith(data) for n, data in previous.items()),
              'overlap or prefix changed')
        if key == 'ready':
            check(meta['snapshot_sha256'] == base['snapshot_sha256'], 'ready changed')
        else:
            report.update(clients(logs['serial.log'], ready, display))
        # The clients snapshot is non-atomic. Its runner part might precede the
        # marker. Never use it as the boundary or count its frames as new.
        item = dict(snapshot_sha256=meta['snapshot_sha256'], observed_utc=meta['observed_utc'])
        if key == 'clients':
            check(logs['runner.log'].count(b'native-presenter capture=') == 1,
                  'premature request')
        else:
            item.update(before_request(logs['runner.log']))
        if key == 'ready':
            check(item['producer'] < 10**10, 'sender baseline range')
            report['preclient_producer'] = item['producer']
        if key == 'resource':
            check(item['last_resource_producer'] > report['observations']['boundary']['producer'],
                  'no new resource observation after clients')
        report['observations'][key] = item
        previous, finished = logs, end
    report['phase'] = key
    if collected is not None:
        report.update(collection(collected, publication, cfg['binding'], previous,
                                 report['preclient_producer'], ready, display))
        report['phase'] = 'collected'
    return report


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--config', required=True, type=Path)
    parser.add_argument('--config-sha256', required=True)
    parser.add_argument('snapshots', nargs='+', type=Path)
    parser.add_argument('--collected', type=Path)
    parser.add_argument('--publication', type=Path)
    try:
        args = vars(parser.parse_args())
        expected = args.pop('config_sha256')
        check(digest(boot.read(args['config'], 16384)) == expected, 'configuration seal')
        report = verify(**args)
    except (OSError, ValueError, TypeError, IndexError, KeyError, OverflowError, RecursionError):
        print(json.dumps({'verified': False}))
        raise SystemExit(2)
    print(json.dumps({'verified': True, **report}, indent=2))
