#!/usr/bin/env python3
"""Read one sealed S36 wide-y four-row GPU_SUBMITS archive. Offline only."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import stat
import sys
import types

ROOT = Path(os.environ.get('EXOBOOT_ROOT', Path(__file__).resolve().parents[3]))/'docs/evidence'
PARSER = 'p1-guest-3d-interval-20261220/check_submits.py'
PARSER_SHA = '7664bc65bda28a8fc617671c4d5099a693244365d1c130f81cf3f3f72525304e'
PLAN = 'p1-stock-installed1280-candidate-20261220/candidate.py'
PLAN_SHA = 'df692708cbc41ec2b08cc27ee2b58b304317ccdcd3450e8584b8c3c564d16844'
BASE = 'fdbb834aa9efd8de741ffcfb0e60666f1116df6a17f2857148ea6fd03f0a8814'
SELECTOR = '720x1280:0:wide-y'
ARGV_SHA = '5693e18403d864f8a50b65c9b91aa8793bc124a651aac06b655dff6aa0eff76f'
VIEW = 'native-presenter view=hoag-virtual-v1 virtual=1280x720 flip_y=1 filter=linear-full-nearest-crop'
OPEN = ('native-presenter open native=720x1280 guest=1280x720 rotation=0 '
        'vendor=NVIDIA Corporation renderer=NVIDIA Tegra X1 (rev B) (nvgpu)/integrated cpu_upload=0 readback=0')
BINARY_SHA = '4f1531806a04e0a2cd56dfad93d109201e3395766741d12e496f16ca097ea057'
SCHEMA = 'p1-submit-installed1280-wide-y-analysis-v1'


def need(condition):
    if not condition:
        raise ValueError('unsupported S36 wide-y evidence')


def source(path, seal):
    info = path.lstat()
    need(stat.S_ISREG(info.st_mode) and info.st_size <= 65536)
    raw = path.read_bytes()
    need(sha256(raw).hexdigest() == seal)
    module = types.ModuleType(path.stem)
    module.__file__ = str(path)
    previous = sys.dont_write_bytecode
    try:
        sys.dont_write_bytecode = True
        exec(compile(raw, str(path), 'exec'), module.__dict__)
    finally:
        sys.dont_write_bytecode = previous
    return module


def _parser(evidence):
    """Adapt only the output contract in a fresh private instance of the pinned parser."""
    g = source(evidence/PARSER, PARSER_SHA)
    words = source(evidence/PLAN, PLAN_SHA).profile()

    def wire():
        return b''.join(w.encode('ascii') + b'\0' for w in words)

    baseline = wire()
    need(len(words) == 30 and words[24] == '--gpu-output=720x1280:90')
    need((len(baseline), g.sha(baseline)) == (1040, BASE))
    config = g.arguments(baseline)  # Only stock, budget, input and disk fields are returned.
    words[24] = '--gpu-output=' + SELECTOR
    selected = wire()
    need((len(selected), g.sha(selected)) == (1046, ARGV_SHA))

    def arguments(data):
        need(type(data) is bytes and data == selected)
        return config

    original_backend, original_identity = g.backend, g.identity

    def identity(record, binary):
        need(type(binary) is str and binary == BINARY_SHA)
        original_identity(record, binary)

    def backend(lines, pid):
        need(lines[:2] == [VIEW, OPEN])
        original_backend(lines[1:], pid)

    g.arguments, g.OPEN, g.backend, g.identity = arguments, OPEN, backend, identity
    return g


def archive(folder, digest, binary, plasma_digest=None, *, evidence=ROOT):
    need(type(binary) is str and binary == BINARY_SHA)
    g = _parser(evidence)
    result = g.archive(folder, digest, binary, plasma_digest)
    need(result['schema'] == 'p1-submit-installed1280-analysis-v1')
    return dict(result, schema=SCHEMA, argv_nul_sha256=ARGV_SHA, argv_bytes=1046,
                output=SELECTOR, presenter_view='hoag-virtual-v1', flip_y=1,
                rotation=0, backing_version=0, panel_orientation_verified=False,
                package_provenance_verified_by_checker=False)


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    cli.add_argument('folder', type=Path)
    for name in ('interval', 'binary', 'plasma-receipt'):
        cli.add_argument('--'+name+'-sha256', action='append', required=name != 'plasma-receipt')
    cli.add_argument('--evidence', action='append', type=Path)
    args = cli.parse_args(argv)
    try:
        need(all(p is None or len(p) == 1 for p in (args.interval_sha256, args.binary_sha256,
                                                    args.plasma_receipt_sha256, args.evidence)))
        report = archive(args.folder, args.interval_sha256[0], args.binary_sha256[0],
                         (args.plasma_receipt_sha256 or [None])[0], evidence=(args.evidence or [ROOT])[0])
    except (ValueError, KeyError, TypeError, IndexError, OSError, OverflowError, RecursionError):
        print('Rejected. Missing package pin or inconsistent S36 wide-y archive.', file=sys.stderr)
        return 1
    print(json.dumps(report, sort_keys=True, indent=2))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
