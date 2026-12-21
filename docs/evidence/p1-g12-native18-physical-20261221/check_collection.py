#!/usr/bin/env python3
"""Read-only final G12 interval replay with runner and export checks."""
import argparse
import json
from pathlib import Path

import g12_timeline_02 as timeline
import verify_physical_g12 as sealed
import verify_g12_client_interval as interval
from verify_g12_prefix import read, digest, check

capture = interval.capture


def review(config, snapshots, collected, publication):
    report = interval.verify(config, snapshots, collected, publication)
    raw = read(collected/'receipt.json', 65536)
    receipt = json.loads(raw, object_pairs_hook=capture.pairs)
    pins = sealed.prefix.binding.checked(receipt['binding'])
    result = receipt['validation']
    check(receipt['schema'] == 'g12-capture-collection-v1'
          and receipt['reader_sha256'] == capture.READER_SHA
          and receipt['sample'] == sealed.prefix.binding.SAMPLE
          and receipt['runtime'] == sealed.prefix.binding.RUNTIME
          and receipt['publication_hashes_checked'] is True
          and receipt['static_capture_reread_equal'] is True
          and receipt['stored_identity_reread_equal'] is True
          and receipt['snapshot_atomic'] is receipt['live_owner_checked_here'] is False,
          'receipt scope')
    identity = {k: pins[k] for k in sealed.prefix.binding.IDENTITY}
    check(report['binding_sha256'] == receipt['binding_sha256'] == sealed.prefix.binding.binding_sha(pins)
          and json.dumps(receipt['identity'], sort_keys=True) == json.dumps(identity, sort_keys=True)
          and digest(json.dumps(result, sort_keys=True, allow_nan=False).encode()) == report['validation_sha256'],
          'receipt binding')
    static = {k: read(collected/k, limit) for k, limit in capture.STATIC_CAPTURE.items()}
    capture.check_publication(read(publication, 4096), static)
    check(receipt['files'] == capture.manifest(static), 'static manifest')
    logs = {k: read(collected/k, limit) for k, limit in capture.LOGS.items()}
    check(all(receipt['private_source_hashes'][k] == v for k, v in capture.manifest(logs).items()),
          'source manifest')
    check(all(report[k+'_sha256'] == digest(logs[k+'.log']) for k in ('runner', 'serial')),
          'changed collection logs')
    capture.match_observation(report['observations']['resource'], result['frame'])
    # A legitimate terminal record may be appended after successful publication.
    # Require the same profile and accounting through the exact completion row.
    line = b'\n'+result['presenter']['complete'].encode('ascii')
    check(logs['runner.log'].count(line+b'\n') == 1, 'completion boundary')
    end = logs['runner.log'].index(line+b'\n') + len(line) + 1
    progress = sealed.prefix.progress(logs['runner.log'][:end], pins['runner_pid'])
    cache = timeline.sequence(logs['runner.log'][:end], progress['samples_checked'])
    check(read(collected/'receipt.json', 65536) == raw, 'receipt changed')
    return dict(**report, receipt_sha256=digest(raw), runtime_through_capture=progress,
                cache_through_capture=cache)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for name in ('config', 'collected', 'publication'):
        cli.add_argument('--'+name, type=Path, required=True)
    cli.add_argument('--config-sha256', required=True)
    cli.add_argument('snapshots', nargs=4, type=Path)
    try:
        args = vars(cli.parse_args())
        check(digest(read(args['config'], 16384)) == args.pop('config_sha256'), 'configuration seal')
        result = review(**args)
    except sealed.ERRORS:
        print(json.dumps({'verified': False}))
        raise SystemExit(2)
    print(json.dumps({'verified': True, **result}, indent=2))
