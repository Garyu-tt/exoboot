#!/usr/bin/env python3
"""Seal a G12 offline proof index from already retained, independently checked inputs."""
import argparse
import json
import os
from pathlib import Path
import verify_physical_g12 as v

b = v.prefix


def encoded(value):
    return (json.dumps(value, indent=2)+'\n').encode('ascii')


def bind(private, observations, binding, binding_sha256, supervisor_pid, identity_sha256,
         initial, initial_sha256, stat_sha256):
    v.canonical(private)
    v.canonical(observations)
    v.check(observations != private and observations not in private.parents
            and private not in observations.parents, 'separate control directory')
    v.snapshot_name(initial)
    v.sealed(binding, binding_sha256)
    pins = v.checked_plan(b.binding.load(binding))
    v.check(stat_sha256 not in b.binding.OLD and initial_sha256 not in b.binding.OLD, 'stale baseline')
    v.check(type(supervisor_pid) is int and 1 < supervisor_pid < 4194304
            and supervisor_pid not in b.binding.STALE_PIDS | {pins['runner_pid'], pins['server_pid']},
            'supervisor')
    config = dict(schema='p1-g12-offline-proof-v1', binding=pins, supervisor_pid=supervisor_pid,
                  observer_identity_sha256=identity_sha256, anchors=dict.fromkeys(b.STAGES))
    v.sealed(observations/'identity.json', identity_sha256)
    v.pinned_observer(observations, config)
    root = observations/initial
    v.check(not root.is_symlink() and root.is_dir(), 'first proof')
    v.sealed(root/'snapshot.json', initial_sha256)
    for suffix in ('.before','.after'):
        v.sealed(root/('runner-start.stat'+suffix), stat_sha256)
    _, report, _, _ = b.load(root, config)
    v.check(report['snapshot_sha256'] == initial_sha256, 'changed baseline')
    cfg = encoded(config)
    meta = encoded(v.pins_fields(observations, private, config, initial, initial_sha256,
                                 stat_sha256, v.sha(cfg)))
    dest = private/'reader.pins.json'
    index = private/'proof-00.json'
    for p in (dest,index,*(private/f'proof-{i:02d}-{k}.json' for i,k in enumerate(b.STAGES,1))):
        v.check(not p.exists() and not p.is_symlink(), 'already reserved')
    for p, data in ((index,cfg), (dest,meta)):
        with p.open('xb') as f:
            f.write(data)
    v.Reader(dest, v.sha(meta))
    return dict(schema=v.VERSION, reader_pins_sha256=v.sha(meta),
                proof_00_sha256=v.sha(cfg), first_snapshot_sha256=initial_sha256,
                binding_sha256=b.binding.binding_sha(pins))


def cli():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('private','observations','binding'):
        p.add_argument('--'+name, type=Path, required=True)
    for name in ('initial','initial-sha256','stat-sha256','binding-sha256','identity-sha256'):
        p.add_argument('--'+name, required=True)
    p.add_argument('--supervisor-pid', type=int, required=True)
    args = p.parse_args()
    os.umask(0o077)
    try:
        result = bind(**vars(args))
    except v.ERRORS:
        print(json.dumps({'bound':False}))
        return 2
    print(json.dumps(result, indent=2))
    return 0


if __name__ == '__main__':
    raise SystemExit(cli())
