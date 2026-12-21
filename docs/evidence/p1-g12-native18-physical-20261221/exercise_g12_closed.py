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
    sealer=source/'seal_g12_reader.py'
    if (sealer.is_symlink() or not sealer.is_file() or sealer.stat().st_size > 65536 or
        hashlib.sha256(sealer.read_bytes()).hexdigest() !=
            'd413d90a10a4bbdc1b607875254372c987dce2962d3f5260d63e9225f8d1ebca'):
        raise ValueError('unexpected G12 reader sealer')
    sys.path.insert(0,str(source.resolve()))
    import seal_g12_reader as s
    with tempfile.TemporaryDirectory(dir=workdir) as tmp:
        base=Path(tmp).resolve()
        for sub in ('p1-g04-native12-physical-20261220/collect_g04_capture.py',
                    'p1-guest-3d-interval-20261220/check_submits.py'):
            (base/sub).parent.mkdir()
            (base/sub).write_bytes(s.read(evidence/sub))
        cfg=json.loads(s.read(source/'reader-sources.template.json'),object_pairs_hook=s.unique)
        cfg.update(observer_sha256=None,native18_sha256=None,launcher_sha256=None)
        s.require(s.sha((json.dumps(cfg,indent=2)+'\n').encode()) ==
                  '1bff82110deab8fddf0baa9dadf8eac3d63a0c832f0214d0cee9d73908ad87b2')
        cfg.update(observer_sha256=s.sha(b'synthetic observer'),
                   native18_sha256=s.sha(b'synthetic Native18'),launcher_sha256=s.sha(b'synthetic launcher'))
        raw=json.dumps(cfg).encode()
        contract=base/'synthetic.json'
        contract.write_bytes(raw)
        stage=base/'reader'
        s.freeze(contract,s.sha(raw),source,stage)
        for name,pin in (
            ('proof.template.json','745862de740daafc2a8e30dfb2385182f9459fcd3efbcc7c208c9a5e74a4b605'),
            ('g12_interval_fixture.py','facd832e7fd915179bf10edd9399dfbd61282c01eb3cd16db32fc80918cca987'),
            ('test_g12_reader.py','b53947a436715d55d6922c967ca46a855e2c9a71a6232665485558b4020dddd5'),
            ('test_g12_proofs.py','39ec724ff923f09de918605c5ccddd7b242d10b9e6306a851b58e10581af2f28')):
            data=s.read((source if name=='proof.template.json' else fixtures)/name)
            s.require(s.sha(data)==pin)
            (stage/name).write_bytes(data)
        for name in ('verify_g12_closed.py','test_g12_closed.py'):
            (stage/name).write_bytes(s.read(here/name))
        sys.path.insert(0,str(stage))
        prev=tempfile.tempdir
        tempfile.tempdir=str(base)
        try:
            suite=unittest.defaultTestLoader.loadTestsFromName('test_g12_closed')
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
