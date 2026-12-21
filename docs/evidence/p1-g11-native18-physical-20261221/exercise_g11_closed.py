#!/usr/bin/env python3
"""Stage public sources and a synthetic reader in a disposable local directory."""
import argparse
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest


def run(source, workdir, evidence=None, fixtures=None):
    here = Path(__file__).resolve().parent
    if evidence is None:
        evidence = source.parent
    if fixtures is None:
        fixtures = source
    sealer=source/'seal_g11_reader.py'
    if (sealer.is_symlink() or not sealer.is_file() or sealer.stat().st_size > 65536 or
        hashlib.sha256(sealer.read_bytes()).hexdigest() !=
            '0d92ea9b92fee2ef6381b965ba642ddaf49454d978893315e484bd3eff5e8f2a'):
        raise ValueError('unexpected G11 reader sealer')
    sys.path.insert(0,str(source.resolve()))
    import seal_g11_reader as s
    with tempfile.TemporaryDirectory(dir=workdir) as tmp:
        base=Path(tmp).resolve()
        for sub in ('p1-g04-native12-physical-20261220/collect_g04_capture.py',
                    'p1-guest-3d-interval-20261220/check_submits.py'):
            (base/sub).parent.mkdir()
            (base/sub).write_bytes(s.read(evidence/sub))
        cfg=json.loads(s.read(source/'reader-sources.template.json'),object_pairs_hook=s.unique)
        cfg.update(observer_sha256=None,native18_sha256=None,launcher_sha256=None)
        s.require(s.sha((json.dumps(cfg,indent=2)+'\n').encode()) ==
                  'f69c9b9e16922e04b70d250aab8663aafe7e670f8773e4fe00654a47778aa01d')
        cfg.update(observer_sha256=s.sha(b'synthetic observer'),
                   native18_sha256=s.sha(b'synthetic Native18'),launcher_sha256=s.sha(b'synthetic launcher'))
        raw=json.dumps(cfg).encode()
        contract=base/'synthetic.json'
        contract.write_bytes(raw)
        stage=base/'reader'
        s.freeze(contract,s.sha(raw),source,stage)
        for name,pin in (
            ('proof.template.json','fe4019c95a5c34dbe69cf74aa92b7c18ede719284bcbe944d578d978c4ce4ff7'),
            ('g11_interval_fixture.py','b70c1e3fd93f2890f84e5fe25a6e299c371ee6996ad153e8df75e82f0e78277b'),
            ('test_g11_reader.py','c7f153373c6fb9bb0b4579b627f97b5da852898b9d57ff298a8f68d716f7eb40'),
            ('test_g11_proofs.py','a1f4c253bd5d440a3b75bb7d942ad02af5b557b1ddd2daaef1e5c6f81dda5ee3')):
            data=s.read((source if name=='proof.template.json' else fixtures)/name)
            s.require(s.sha(data)==pin)
            (stage/name).write_bytes(data)
        for name in ('verify_g11_closed.py','test_g11_closed.py'):
            (stage/name).write_bytes(s.read(here/name))
        sys.path.insert(0,str(stage))
        prev=tempfile.tempdir
        tempfile.tempdir=str(base)
        try:
            suite=unittest.defaultTestLoader.loadTestsFromName('test_g11_closed')
            result=unittest.TextTestRunner(verbosity=2).run(suite)
            return result.wasSuccessful() and not result.skipped and result.testsRun == 32
        finally:
            tempfile.tempdir=prev
            sys.path.pop(0)
            sys.path.pop(0)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__,allow_abbrev=False)
    parser.add_argument('--source',type=Path,default=Path(__file__).resolve().parent)
    parser.add_argument('--evidence',type=Path)
    parser.add_argument('--fixtures',type=Path)
    parser.add_argument('--workdir',type=Path)
    raise SystemExit(0 if run(**vars(parser.parse_args())) else 1)
