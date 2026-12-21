#!/usr/bin/env python3
"""Replay local G12 snapshots. No network, process inspection, signals or guest input."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent
MODULES = HERE
# Unbound sources fail before loading adjacent modules. Fill with seal_g12_reader.py.
CODE = None
OBSERVER = None
NATIVE = None
LAUNCHER = None
ARGV = None
G11_STAT = '5d70580eeaa8084555e14efdab7f152268210246790762e5735d535c0ea1a28f'
G11 = 'dc78869547d8aab1fe00a6628cb32180f4f19be7a396754e3f8773c9654074a2'
G11_RECORD = {'g11_requests_sha256': 'ce278418fc8a3c34c1034ef63d7548e6a41424c99e01a64610cfaa3913e08600', 'g11_closure_sha256': '47a313c45b2ce77e9512d8c4874687c6637590fd9d25e4a6d0b6964a6199ddbb', 'g11_contract_sha256': 'de94b1418773c68b05ce913cef20229ba86e6facdba50323c33ddd5796f037be', 'g11_chain_sha256': '171bb6ab24ce8834275e171db87a23b30382258e910ce747d44f3439118fdd65', 'g11_terminal_kind': 'budget'}
ERRORS = (OSError, ValueError, TypeError, IndexError, KeyError, OverflowError, RecursionError)


def check(ok, reason):
    if not ok:
        raise ValueError(reason)


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def digest(path, limit=65536):
    check(not path.is_symlink() and path.is_file() and 0 < path.stat().st_size <= limit, 'regular file')
    with path.open('rb') as f:
        data = f.read(limit+1)
    check(0 < len(data) <= limit, 'size changed')
    return sha(data)


check(type(CODE) is dict and len(CODE) == 11 and
      all(type(x) is str and re.fullmatch('[a-f0-9]{64}', x) and len(set(x)) > 1
          for x in (OBSERVER, NATIVE, LAUNCHER, ARGV, *CODE.values())),
      'unbound reader or missing hash')
check(MODULES.resolve() == MODULES, 'module directory')
for name, seal in CODE.items():
    check(digest(MODULES/name) == seal, 'source changed')
from g12_templates import EVIDENCE
legacy = EVIDENCE/'p1-g04-native12-physical-20261220'/'collect_g04_capture.py'
check(legacy.resolve() == legacy and digest(legacy) ==
      '6b97ca7fbe34ed4ec4e64a766ed87eb0328d267e0f65aa7eef1a0542279a9563', 'frame parser')
import verify_g12_prefix as prefix
import verify_g12_readiness as ready
import verify_g12_setup as setup
import verify_g12_xorg as server

ORDER = prefix.STAGES
PHASES = ORDER + ('early', 'setup', 'dispatch', 'pending', 'ready')
VERSION = 'g12-local-reader-v1'
check(prefix.binding.G11_TERMINAL_SHA == G11 and
      {458, 1787, 1794, 1849, 18722, 20305, 20312, 20368, 9027, 10716, 10723, 10824} <= prefix.binding.STALE_PIDS and
      prefix.binding.NONCE == 'ba21abafcf9c488b9c9b3a4bbe0ebf1a' and
      prefix.ARGV == prefix.binding.ARGV == ARGV and
      prefix.binding.RUNTIME == '/run/p0/p1-native18-physical-01/linux_direct16' and
      prefix.binding.SAMPLE == '/run/p0/p1-stock-gpu-g12-01/sample-g12', 'G12 route')


def checked_plan(pins):
    p = prefix.binding.checked(pins)
    check(p['runner_starttime'] > 28777576 and p['server_starttime'] > 28777576 and
          (p['native18_sha256'], p['launcher_sha256'], p['argv_nul_sha256']) ==
          (NATIVE, LAUNCHER, ARGV), 'unapproved build or stale identity')
    return p


def canonical(path):
    check(path.is_absolute() and path.resolve() == path and path.is_dir() and not path.is_symlink(),
          'absolute existing canonical directory')


def snapshot_name(token):
    check(type(token) is str and re.fullmatch(r'proof-[0-9]{8}T[0-9]{6}\.[0-9]{6}Z', token),
          'snapshot name')


def json_file(path):
    return json.loads(prefix.read(path, 16384), object_pairs_hook=prefix.pairs)


def pins_fields(obs, private, cfg, initial, initial_sha256, stat_sha256, index_sha256):
    return dict(schema=VERSION, observations=str(obs), private=str(private), initial=initial,
                initial_sha256=initial_sha256, runner_start_stat_sha256=stat_sha256,
                proof_00_sha256=index_sha256, binding_sha256=prefix.binding.binding_sha(cfg['binding']),
                observer_identity_sha256=cfg['observer_identity_sha256'])


def pinned_observer(obs, cfg):
    canonical(obs)
    check(obs.name == 'observation-loop-01', 'observer path')
    expected = {k:cfg['binding'][k] for k in prefix.binding.IDENTITY}
    identity = json_file(obs/'identity.json')
    check(digest(obs/'identity.json') == cfg['observer_identity_sha256'] and
          identity == dict(schema='p1-g12-http-identity-v1', **expected)
          and all(type(identity[k]) is type(v) for k,v in expected.items()), 'identity')
    check(digest(obs/'observer.py') == OBSERVER, 'observer code')
    launch = json_file(obs/'launch.json')
    plan = launch['expected_run']
    check(launch['schema'] == 'p1-g12-observation-loop-v1' and launch['identity'] == expected
          and all(type(launch['identity'][k]) is type(v) for k,v in expected.items())
          and launch['identity_sha256'] == cfg['observer_identity_sha256']
          and launch['observer_sha256'] == OBSERVER and launch['base_url'] == prefix.BASE
          and launch['g11_start_stat_sha256'] == G11_STAT
          and type(launch['g11_server_tick']) is int and launch['g11_server_tick'] == 28777576
          and all(launch.get(k) == v for k,v in G11_RECORD.items())
          and launch['expected_guest_nonce'] == prefix.binding.NONCE
          and launch['g11_snapshot_sha256'] == G11 and launch['g11_closed_utc'] == prefix.G11_CLOSED,
          'observer contract')
    check(plan == dict(sample=prefix.binding.SAMPLE, runtime='Native18',
                      runtime_path=prefix.binding.RUNTIME, argv_nul_bytes=779, argv_nul_sha256=ARGV,
                      hosted_layout='installed1280', installer_capable=False, cow=False,
                      ram_mib=1280, instructions=12000000000, calls=1650000, disk='ro',
                      g02_initrd_sha256='4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3')
          and all(type(plan[k]) is int for k in ('argv_nul_bytes','ram_mib','instructions','calls'))
          and plan['cow'] is False and plan['installer_capable'] is False, 'observer plan')


def sealed(path, expected):
    check(prefix.seal(expected) and digest(path) == expected, 'missing or incorrect pin')


class Reader:
    def __init__(self, pins, pins_sha256):
        sealed(pins, pins_sha256)
        values = json_file(pins)
        self.obs = Path(values['observations'])
        self.private = Path(values['private'])
        canonical(self.private)
        check(self.private == pins.parent.resolve() and self.private != self.obs, 'separate control directory')
        self.index = self.private/'proof-00.json'
        sealed(self.index, values['proof_00_sha256'])
        self.cfg = prefix.configuration(self.index)
        check(all(value is None for value in self.cfg['anchors'].values()), 'nonempty root')
        self.initial = values['initial']
        snapshot_name(self.initial)
        self.stat = values['runner_start_stat_sha256']
        check(self.stat not in prefix.binding.OLD and values['initial_sha256'] not in prefix.binding.OLD, 'stale baseline')
        check(values == pins_fields(self.obs, self.private, self.cfg, self.initial, values['initial_sha256'],
                                    self.stat, values['proof_00_sha256']), 'reader pins')
        pinned_observer(self.obs, self.cfg)
        self.head, _, self.start, self.finish = self.snapshot(self.initial, values['initial_sha256'])

    def snapshot(self, token, pin):
        snapshot_name(token)
        p = self.obs/token
        check(not p.is_symlink() and p.is_dir(), 'checkpoint directory')
        sealed(p/'snapshot.json', pin)
        for suffix in ('.before','.after'):
            sealed(p/('runner-start.stat'+suffix), self.stat)
        logs, report, begin, end = prefix.load(p, self.cfg)
        check(report['snapshot_sha256'] == pin, 'snapshot changed')
        if token != self.initial:
            check(self.finish < begin and all(logs[k].startswith(v) for k,v in self.head.items()),
                  'different initial prefix')
        return logs, report, begin, end

    def anchor(self, stage):
        return self.private/f'proof-{ORDER.index(stage)+1:02d}-{stage}.json'

    def previous(self, phase):
        cfg = json_file(self.index)
        current = self.index
        for stage in ORDER:
            if stage == phase or (phase == 'setup' and stage == 'manifests') or phase == 'early':
                break
            path = self.anchor(stage)
            if not path.exists():
                check(not path.is_symlink() and stage in ('started','manifests'), 'missing anchor')
                continue
            obj = prefix.configuration(path)
            item = obj['anchors'][stage]
            cfg['anchors'][stage] = item
            check(item and cfg == obj, 'anchor chain')
            self.snapshot(item['snapshot'], item['snapshot_sha256'])
            current = path
        return current, cfg

    def verify(self, phase, token, pin, record=False):
        check(phase in PHASES and (not record or phase in ORDER), 'phase')
        self.snapshot(token, pin)
        p = self.obs/token
        config, cfg = self.previous(phase)
        if phase in ('early', 'prompt'):
            report = prefix.verify(p, config, phase == 'prompt')
        elif phase in ('started','readiness'):
            report = ready.verify(p, config, phase == 'started')
        elif phase == 'setup':
            report = setup.verify(p, config)
        else:
            report = server.verify(p, config, phase)
        check(report['snapshot_sha256'] == pin and digest(p/'snapshot.json') == pin, 'result changed')
        if phase in ORDER:
            item = report['anchor']
            check(item['snapshot_sha256'] == pin and item['stage'] == phase, 'anchor pin')
            cfg['anchors'][phase] = item
            data = (json.dumps(cfg, indent=2)+'\n').encode()
            path = self.anchor(phase)
            if path.exists():
                check(prefix.read(path, 16384) == data, 'conflicting anchor')
            elif record:
                for key in ORDER[ORDER.index(phase)+1:]:
                    later = self.anchor(key)
                    check(not later.exists() and not later.is_symlink(), 'later seal exists')
                with path.open('xb') as f:
                    f.write(data)
            if path.exists():
                report['sealed_config'] = [path.name, digest(path)]
        return report


def add_pins(parser):
    parser.add_argument('--pins', type=Path, required=True)
    parser.add_argument('--pins-sha256', required=True)


def cli():
    p = argparse.ArgumentParser(description=__doc__)
    add_pins(p)
    p.add_argument('phase', choices=PHASES)
    p.add_argument('proof')
    p.add_argument('sha256')
    p.add_argument('mode', choices=('check','seal'))
    args = p.parse_args()
    os.umask(0o077)
    try:
        reader = Reader(args.pins, args.pins_sha256)
        result = reader.verify(args.phase, args.proof, args.sha256, args.mode == 'seal')
    except ERRORS:
        print(json.dumps({'verified':False}))
        return 2
    print(json.dumps(result, indent=2))
    return 0


if __name__ == '__main__':
    raise SystemExit(cli())
