#!/usr/bin/env python3
"""Independent offline S36 wide-y gate for the existing prefix.json consumer."""
import argparse
from hashlib import sha256
from pathlib import Path
import stat
import sys
import types

HERE = Path(__file__).resolve().parent
INTERVAL_SHA = '80644631236f69a3b2e17d450e86288783b9477fc3916a9352697f3eeaa77669'
S36 = '5693e18403d864f8a50b65c9b91aa8793bc124a651aac06b655dff6aa0eff76f'


def need(valid):
    if not valid:
        raise ValueError('inconsistent wide-y prefix')


def reader(directory):
    path = directory/'check_wide_interval.py'
    info = path.lstat()
    need(stat.S_ISREG(info.st_mode) and info.st_size <= 65536)
    raw = path.read_bytes()
    need(sha256(raw).hexdigest() == INTERVAL_SHA)
    c = types.ModuleType('wide_interval')
    c.__file__ = str(path)
    exec(compile(raw, str(path), 'exec'), c.__dict__)
    need(c.S36 == c.w.ARGV_SHA == S36 and c.w.SELECTOR == '720x1280:0:wide-y')
    return c


def _prefix(c, folder, link_sha256, receipt_sha256, binary_sha256, evidence):
    """The join independently recomputes these exact bytes from the same sealed files."""
    p, g = c.shared(evidence).sources(evidence)
    g.pin(binary_sha256)
    need(binary_sha256 not in g.LEGACY | {c.REFERENCE, S36})
    result = p.verify(folder, link_sha256, receipt_sha256, evidence)
    need(result['compatible'] and result['probe_digest_record_matches'])
    need(result['link_sha256'] == link_sha256 and result['receipt_sha256'] == receipt_sha256)
    argv = p.read(folder/'argv.nul', 1046, S36)
    c.w._parser(evidence).arguments(argv)
    link = p.parse(p.read(folder/'link.json', 16384, link_sha256))
    for stage in ('boot', 'prompt', 'ready', 'reply'):
        owner = link[stage]['identity']
        g.integer(owner['host_pid'], 2, 4194303)
        need(owner['argv_nul_sha256'] == S36 and owner['binary_sha256'] == binary_sha256)
    return p.stdout(result)


def verify(folder, link_sha256, receipt_sha256, binary_sha256, *, evidence=None):
    c = reader(HERE)
    evidence = c.ROOT if evidence is None else evidence
    c.candidate(evidence, binary_sha256, 0)
    return _prefix(c, folder, link_sha256, receipt_sha256, binary_sha256, evidence)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    ap.add_argument('folder', type=Path)
    for name in ('link', 'receipt', 'binary'):
        ap.add_argument('--'+name+'-sha256', required=True, action='append')
    ap.add_argument('--evidence', type=Path, action='append')
    args = vars(ap.parse_args(argv))
    try:
        folder = args.pop('folder')
        need(all(v is None or len(v) == 1 for v in args.values()))
        raw = verify(folder, **{k:v[0] for k,v in args.items() if v is not None})
    except (OSError, ValueError, TypeError, KeyError, IndexError, AttributeError,
            OverflowError, RecursionError):
        print('Rejected. Unbound package or inconsistent S36 wide-y prefix.', file=sys.stderr)
        return 2
    sys.stdout.buffer.write(raw)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
