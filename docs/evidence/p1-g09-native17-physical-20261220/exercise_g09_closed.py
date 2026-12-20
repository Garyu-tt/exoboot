#!/usr/bin/env python3
"""Stage public sources and a synthetic reader in a disposable local directory."""
import argparse
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest


def run(source, workdir, evidence=None):
    here = Path(__file__).resolve().parent
    if evidence is None:
        evidence = source.parent
    sealer=source/'seal_g09_reader.py'
    if (sealer.is_symlink() or not sealer.is_file() or sealer.stat().st_size > 65536 or
        hashlib.sha256(sealer.read_bytes()).hexdigest() !=
            'b5cc87262c30fe3850ad64a43265c90e7c3cec358fafb08c393b9a4ce5a4f1e4'):
        raise ValueError('unexpected G09 reader sealer')
    sys.path.insert(0,str(source.resolve()))
    import seal_g09_reader as s
    with tempfile.TemporaryDirectory(dir=workdir) as tmp:
        base=Path(tmp).resolve()
        for sub in ('p1-g04-native12-physical-20261220/collect_g04_capture.py',
                    'p1-guest-3d-interval-20261220/check_submits.py'):
            (base/sub).parent.mkdir()
            (base/sub).write_bytes(s.read(evidence/sub))
        cfg=json.loads(s.read(source/'reader-sources.template.json'),object_pairs_hook=s.unique)
        cfg.update(observer_sha256=None,native17_sha256=None,launcher_sha256=None)
        s.require(s.sha((json.dumps(cfg,indent=2)+'\n').encode()) ==
                  '2a774374aeef988e0f1c37fbbad2f0b549c7919de4e653fe44f326ddc838e133')
        cfg.update(observer_sha256=s.sha(b'synthetic observer'),
                   native17_sha256=s.sha(b'synthetic Native17'),launcher_sha256=s.sha(b'synthetic launcher'))
        raw=json.dumps(cfg).encode()
        contract=base/'synthetic.json'
        contract.write_bytes(raw)
        stage=base/'reader'
        s.freeze(contract,s.sha(raw),source,stage)
        for name,pin in (
            ('proof.template.json','60180f36199973b898e38534e68de29f0dfe18c7a674da3f592defec97987ec4'),
            ('g09_interval_fixture.py','0aa230a98663f73e51314494ff8e4f54bb6b5e5f21426c0cef53d9cba0b12024'),
            ('test_g09_reader.py','9233aa60e407ccf999b98461a3b03bd38b8b5952d89e838b30b0d37ac360f3ca'),
            ('test_g09_proofs.py','8c444c53702c97a4af9a2500c34591c94a90469a25fda0dc471808a4ff7d35bd')):
            data=s.read(source/name)
            s.require(s.sha(data)==pin)
            (stage/name).write_bytes(data)
        for name in ('verify_g09_closed.py','test_g09_closed.py'):
            (stage/name).write_bytes(s.read(here/name))
        sys.path.insert(0,str(stage))
        prev=tempfile.tempdir
        tempfile.tempdir=str(base)
        try:
            suite=unittest.defaultTestLoader.loadTestsFromName('test_g09_closed')
            result=unittest.TextTestRunner(verbosity=2).run(suite)
            return result.wasSuccessful() and not result.skipped and result.testsRun == 23
        finally:
            tempfile.tempdir=prev
            sys.path.pop(0)
            sys.path.pop(0)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__,allow_abbrev=False)
    parser.add_argument('--source',type=Path,default=Path(__file__).resolve().parent)
    parser.add_argument('--evidence',type=Path)
    parser.add_argument('--workdir',type=Path)
    raise SystemExit(0 if run(**vars(parser.parse_args())) else 1)
