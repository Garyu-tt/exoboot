#!/usr/bin/env python3
"""Offline S36 wide-y interval plus one stock GLX control-queue review."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import stat
import sys
import types

ROOT = Path(os.environ.get('EXOBOOT_ROOT', Path(__file__).resolve().parents[3]))/'docs/evidence'
WIDE = 'p1-stock-plasma-wide-20261221'
APP = 'p1-glx-control-queue-20261220'
INTERVAL_SHA = '80644631236f69a3b2e17d450e86288783b9477fc3916a9352697f3eeaa77669'
APPLICATION_SHA = 'e459e2ec85b9b45ccc9368ef32b6624c7877e202b14d14242a9743a0bb2273b9'
STOCK_SHA = '5e6a059ed624f92c3999f1e5ede2c1c34c164cf9e758d9e6adeae29972334c09'
AUDIT_SHA = '3b67262a621465e274c779f51ab13dc3495909d1bf7e261dd0972a06e5d72342'


def need(valid):
    if not valid:
        raise ValueError('incompatible wide-y application archive')


def interval_reader(evidence):
    path = evidence/WIDE/'check_wide_interval.py'
    info = path.lstat()
    need(stat.S_ISREG(info.st_mode) and info.st_size <= 65536)
    blob = path.read_bytes()
    need(sha256(blob).hexdigest() == INTERVAL_SHA)
    module = types.ModuleType('wide_interval')
    module.__file__ = str(path)
    exec(compile(blob, str(path), 'exec'), module.__dict__)
    return module


def _application(c, evidence, host):
    """Provide private pinned dependencies to the unchanged application module."""
    load = c.w.source
    prefix, _ = c.shared(evidence).sources(evidence)
    _, session = prefix.sources(evidence)
    audit = load(evidence/'p1-stock-plasma-route-20261220/audit_stock.py', AUDIT_SHA)
    names = ('audit_stock','review_stock','check_session','check_submits')
    previous = {k:sys.modules[k] for k in names if k in sys.modules}
    paths = sys.path[:]
    try:
        sys.modules['audit_stock'] = audit
        sys.modules['review_stock'] = load(evidence/APP/'review_stock.py', STOCK_SHA)
        sys.modules['check_session'] = session
        sys.modules['check_submits'] = host
        return load(evidence/APP/'review_application.py', APPLICATION_SHA)
    finally:
        sys.path[:] = paths
        for k in names:
            sys.modules.pop(k, None)
        sys.modules.update(previous)


def verify(folder, application_sha256, link_sha256, receipt_sha256, interval_sha256,
           binary_sha256, *, evidence=ROOT):
    c = interval_reader(evidence)
    joined = c.verify(folder, link_sha256, receipt_sha256, interval_sha256,
                      binary_sha256, evidence=evidence, backing=0)
    need(joined['compatible'] and joined['kwin_virgl_candidate'])
    # Run the *full* GLX verifier including host.inspect, check_runner_boot and
    # nonempty_bound. The inner pre-reply delta never enters the application bound.
    glx = _application(c, evidence, c.w._parser(evidence))
    client = glx.verify(folder, application_sha256, receipt_sha256, interval_sha256, binary_sha256)
    need(client['plasma_receipt_sha256'] == joined['receipt_sha256'] and
         client['interval_sha256'] == joined['interval_sha256'] and
         client['binary_sha256'] == joined['binary_sha256'])
    need(client['enclosing_host_check']['subject_nonempty_min'] > 0)
    raw = (json.dumps(joined, indent=2, sort_keys=True)+'\n').encode()
    return dict(schema='s36-wide-y-glx-review-v1', link_sha256=link_sha256,
                candidate_report_sha256=joined['candidate_report_sha256'],
                argv_nul_sha256=joined['argv_nul_sha256'], output=joined['output'],
                interval_review_sha256=sha256(raw).hexdigest(), glx=client,
                pre_reply_device_delta_attributed_to_application=False,
                panel_orientation_verified=False, hardware_acceleration_confirmed=False)


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    cli.add_argument('folder', type=Path)
    for pin in ('application', 'link', 'receipt', 'interval', 'binary'):
        cli.add_argument('--'+pin+'-sha256', required=True, action='append')
    cli.add_argument('--evidence', type=Path, action='append')
    args = vars(cli.parse_args(argv))
    try:
        folder = args.pop('folder')
        need(all(v is None or len(v) == 1 for v in args.values()))
        result = verify(folder, **{k:v[0] for k,v in args.items() if v is not None})
    except (ValueError, KeyError, TypeError, IndexError, OSError, AttributeError,
            OverflowError, RecursionError):
        print('Rejected. Unsupported, inconsistent or incomplete S36 GLX evidence.', file=sys.stderr)
        return 2
    print(json.dumps(result, indent=2, sort_keys=True))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
