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
    sealer=source/'seal_g10_reader.py'
    if (sealer.is_symlink() or not sealer.is_file() or sealer.stat().st_size > 65536 or
        hashlib.sha256(sealer.read_bytes()).hexdigest() !=
            '88606a2208cebc60b1bc0ec1edd67590b9edf226ca09b914f581e1adc5d7d9fd'):
        raise ValueError('unexpected G10 reader sealer')
    sys.path.insert(0,str(source.resolve()))
    import seal_g10_reader as s
    with tempfile.TemporaryDirectory(dir=workdir) as tmp:
        base=Path(tmp).resolve()
        for sub in ('p1-g04-native12-physical-20261220/collect_g04_capture.py',
                    'p1-guest-3d-interval-20261220/check_submits.py'):
            (base/sub).parent.mkdir()
            (base/sub).write_bytes(s.read(evidence/sub))
        cfg=json.loads(s.read(source/'reader-sources.template.json'),object_pairs_hook=s.unique)
        cfg.update(observer_sha256=None,native18_sha256=None,launcher_sha256=None)
        s.require(s.sha((json.dumps(cfg,indent=2)+'\n').encode()) ==
                  '2256197b26ec17af4679f1b280d590be837df9876a535da2ad61d717d5fc183a')
        cfg.update(observer_sha256=s.sha(b'synthetic observer'),
                   native18_sha256=s.sha(b'synthetic Native18'),launcher_sha256=s.sha(b'synthetic launcher'))
        raw=json.dumps(cfg).encode()
        contract=base/'synthetic.json'
        contract.write_bytes(raw)
        stage=base/'reader'
        s.freeze(contract,s.sha(raw),source,stage)
        for name,pin in (
            ('proof.template.json','e63b777b20f0b040bba8254db5cacdcdc6fa48966812c9435d25e752fb9fe324'),
            ('g10_interval_fixture.py','fbe2e61f1a06e63f351e1e5d1193cba0f7bed6888d24b15ae3b511ec39d7bfa7'),
            ('test_g10_reader.py','608af7f6a5d19c86ac6733ff72959b298e7386a9663ebd176b2ac7e39842fcb8'),
            ('test_g10_proofs.py','d0f82b3e59ec1c37bbfb4319b11051d4fa5b72e5631374e847b194c2dd59cedf')):
            data=s.read((source if name=='proof.template.json' else fixtures)/name)
            s.require(s.sha(data)==pin)
            (stage/name).write_bytes(data)
        for name in ('verify_g10_closed.py','test_g10_closed.py'):
            (stage/name).write_bytes(s.read(here/name))
        sys.path.insert(0,str(stage))
        prev=tempfile.tempdir
        tempfile.tempdir=str(base)
        try:
            suite=unittest.defaultTestLoader.loadTestsFromName('test_g10_closed')
            result=unittest.TextTestRunner(verbosity=2).run(suite)
            return result.wasSuccessful() and not result.skipped and result.testsRun == 30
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
