#!/usr/bin/env python3
"""Stage public sources and a synthetic reader in a disposable local directory."""
import argparse
import json
from pathlib import Path
import sys
import tempfile
import unittest


def run(source, workdir):
    here = Path(__file__).resolve().parent
    sys.path.insert(0,str(source.resolve()))
    import seal_g08_reader as s
    with tempfile.TemporaryDirectory(dir=workdir) as tmp:
        base=Path(tmp).resolve()
        for sub in ('p1-g04-native12-physical-20261220/collect_g04_capture.py',
                    'p1-guest-3d-interval-20261220/check_submits.py'):
            (base/sub).parent.mkdir()
            (base/sub).write_bytes(s.read(source.parent/sub))
        cfg=json.loads(s.read(source/'reader-sources.template.json'),object_pairs_hook=s.unique)
        cfg.update(native16_sha256=s.sha(b'synthetic Native16'),launcher_sha256=s.sha(b'synthetic launcher'))
        raw=json.dumps(cfg).encode()
        contract=base/'synthetic.json'
        contract.write_bytes(raw)
        stage=base/'reader'
        s.freeze(contract,s.sha(raw),source,stage)
        for name in ('proof.template.json','g08_interval_fixture.py','test_g08_reader.py','test_g08_proofs.py'):
            (stage/name).write_bytes(s.read(source/name))
        for name in ('verify_g08_closed.py','test_g08_closed.py'):
            (stage/name).write_bytes(s.read(here/name))
        sys.path.insert(0,str(stage))
        prev=tempfile.tempdir
        tempfile.tempdir=str(base)
        try:
            suite=unittest.defaultTestLoader.loadTestsFromName('test_g08_closed')
            result=unittest.TextTestRunner(verbosity=2).run(suite)
            return result.wasSuccessful() and not result.skipped
        finally:
            tempfile.tempdir=prev
            sys.path.pop(0)
            sys.path.pop(0)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__,allow_abbrev=False)
    parser.add_argument('--source',type=Path,default=Path(__file__).resolve().parent)
    parser.add_argument('--workdir',type=Path)
    raise SystemExit(0 if run(**vars(parser.parse_args())) else 1)
