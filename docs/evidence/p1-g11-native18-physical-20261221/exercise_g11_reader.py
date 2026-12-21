#!/usr/bin/env python3
"""Reproduce the offline synthetic tests in a private, disposable source copy."""
import argparse
import json
from pathlib import Path
import runpy
import sys
import tempfile
import unittest

import seal_g11_reader as seal

HERE = seal.HERE
OLD = 'p1-g04-native12-physical-20261220'
TESTS = ('test_g11_reader', 'test_g11_proofs', 'test_g11_client_interval', 'test_collection')
TEMPLATE = HERE/'reader-sources.template.json'


class Contract(unittest.TestCase):
    def test_require_complete_independent_contract(self):
        with self.assertRaises(ValueError):
            seal.render(TEMPLATE, seal.sha(TEMPLATE.read_bytes()), self.controls)
        with self.assertRaises(ValueError):
            seal.render(self.contract, seal.sha(b'other'), self.controls)
        with self.assertRaisesRegex(ValueError, 'unbound reader'):
            runpy.run_path(str(HERE/seal.READER))
        with self.assertRaises(FileExistsError):
            seal.freeze(self.contract, self.pin, self.controls, self.stage)

    def check_rejection(self, data):
        probe = self.stage.parent/'refuse.json'
        probe.write_bytes(data)
        with self.assertRaises(ValueError):
            seal.render(probe, seal.sha(data), self.controls)

    def test_invalid_or_stale_hash(self):
        cfg = json.loads(self.contract.read_bytes())
        for key in seal.FIELDS.values():
            for value in (None, '', '0'*64, *seal.STALE):
                with self.subTest(key=key):
                    self.check_rejection(json.dumps(dict(cfg, **{key: value})).encode())
        self.check_rejection(json.dumps(dict(cfg, argv_nul_sha256=seal.sha(b'wrong'))).encode())
        self.check_rejection(json.dumps(dict(cfg, launcher_sha256=cfg['native18_sha256'])).encode())
        self.check_rejection(b'{"schema":"invalid",'+self.contract.read_bytes()[1:])

    def test_every_module_sealed(self):
        cfg = json.loads(self.contract.read_bytes())
        for name in cfg['sources']:
            with self.subTest(name=name):
                bad = dict(cfg['sources'], **{name:seal.sha(b'changed source')})
                self.check_rejection(json.dumps(dict(cfg, sources=bad)).encode())
        for name in seal.MODULES:
            path = self.stage/name
            data = path.read_bytes()
            try:
                path.write_bytes(data + b'\n')
                with self.subTest(name=name), self.assertRaisesRegex(ValueError, 'source changed'):
                    runpy.run_path(str(self.stage/seal.READER))
            finally:
                path.write_bytes(data)


def exercise(controls, evidence, workdir, with_coordinates=False):
    with tempfile.TemporaryDirectory(dir=workdir) as tmp:
        root = Path(tmp).resolve()
        stage = root/'reader'
        (root/OLD).mkdir()
        legacy = Path(OLD)/'collect_g04_capture.py'
        (root/legacy).write_bytes(seal.read(evidence/legacy))
        cfg = json.loads(TEMPLATE.read_bytes(), object_pairs_hook=seal.unique)
        cfg.update(observer_sha256=seal.sha(b'unit observer'),
                   native18_sha256=seal.sha(b'synthetic Native18'), launcher_sha256=seal.sha(b'synthetic launcher'))
        contract = root/'synthetic.json'
        raw = json.dumps(cfg).encode()
        contract.write_bytes(raw)
        pin = seal.sha(raw)
        receipt = seal.freeze(contract, pin, controls, stage)
        seal.require(all(seal.sha((stage/name).read_bytes()) == digest
                         for name, digest in receipt['files'].items()))
        for name in ('proof.template.json', 'g11_interval_fixture.py', *(k+'.py' for k in TESTS)):
            (stage/name).write_bytes(seal.read(HERE/name))
        Contract.stage, Contract.contract, Contract.controls, Contract.pin = stage, contract, controls, pin
        previous = tempfile.tempdir
        sys.path.insert(0, str(stage))
        if with_coordinates:
            sys.path.insert(1, str(HERE/'coordinates'))
        tempfile.tempdir = str(root)
        try:
            loader = unittest.defaultTestLoader
            suite = loader.loadTestsFromTestCase(Contract)
            suite.addTests(loader.loadTestsFromNames(TESTS))
            if with_coordinates:
                suite.addTests(loader.loadTestsFromName('interval_fixture_check'))
            result = unittest.TextTestRunner().run(suite)
            return (result.wasSuccessful() and not result.skipped and
                    result.testsRun == (46 if with_coordinates else 43))
        finally:
            tempfile.tempdir = previous
            sys.path.pop(0)
            if with_coordinates:
                sys.path.pop(0)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--controls', type=Path, default=HERE)
    parser.add_argument('--evidence', type=Path, default=HERE.parent)
    parser.add_argument('--workdir', type=Path)
    parser.add_argument('--with-coordinates', action='store_true',
                        help='Include the three synthetic marker tests with the sealed test reader')
    raise SystemExit(0 if exercise(**vars(parser.parse_args())) else 1)
