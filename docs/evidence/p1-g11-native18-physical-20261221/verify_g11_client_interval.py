#!/usr/bin/env python3
"""Replay local G11 ready, clients, post-client boundary and later resource observations."""
import argparse
import json
from pathlib import Path
import re

import verify_g11_xorg as xorg
from verify_g11_prefix import check, digest

boot, capture = xorg.boot, xorg.capture
CLIENTS = (576, boot.binding.PAYLOADS['clients'])
SEALS = b''.join(x.encode()+b'\r\n' for x in capture.SEAL_ROWS)
PROMPT = boot.PROMPT+xorg.QUERY
FRAME, IMPORT, KINDS = capture.FRAME, capture.IMPORT, capture.KINDS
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


def collection(directory, publication, pins, previous, baseline, ready, display, resource):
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
    result = capture.validate_g11(data['frame.json'], data['frame.ppm'], data['runner.log'],
                                  data['serial.log'], data['capture-request.txt'],
                                  data['capture-status.txt'], data['preclient-producer.txt'], pins)
    capture.match_observation(resource, result['frame'])
    return dict(binding_sha256=boot.binding.binding_sha(pins),
                runner_sha256=digest(data['runner.log']), serial_sha256=digest(data['serial.log']),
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
            baseline = report['preclient_producer'] if key == 'resource' else None
            item.update(capture.observation(logs['runner.log'], cfg['binding']['runner_pid'], baseline))
        if key == 'ready':
            check(item['producer'] < 10**10, 'sender baseline range')
            report['preclient_producer'] = item['producer']
        if key == 'boundary':
            # Independent post-dispatch observation. Append-only logs plus a
            # strictly increasing producer rule exclude an intervening swap.
            check(all(item[k] == report['observations']['ready'][k] for k in
                      ('producer', 'frame', 'last_resource_producer', 'resource_frames')),
                  'changed preclient baseline')
        if key == 'resource':
            boundary = report['observations']['boundary']
            check(boundary['producer'] < item['capture_producer'] <= item['last_resource_producer']
                  <= item['producer'] and item['capture_consumer'] >= item['capture_producer']
                  and boundary['frame'] == item['requested_after_frame'] < item['capture_frame'] <= item['frame']
                  and boundary['resource_frames'] + 1 == item['capture_resource_frame'] <= item['resource_frames'],
                  'first post-boundary resource')
        report['observations'][key] = item
        previous, finished = logs, end
    report['phase'] = key
    if collected is not None:
        report.update(collection(collected, publication, cfg['binding'], previous,
                                 report['preclient_producer'], ready, display,
                                 report['observations']['resource']))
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
