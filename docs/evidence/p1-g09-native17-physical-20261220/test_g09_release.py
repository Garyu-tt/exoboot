"""Public byte verification of the already consumed G09 release. No execution."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import g09_binding as binding
import g09_fixtures as fixtures
import make_launcher as launch
import seal_g09_reader as seal

HERE = Path(__file__).resolve().parent
CONTRACT = '82e293b83c78e732f58d0a526fe29a3165ab2b40d140654ed6559fd01b1bc68d'
SCRIPT = 'f29d1b6878dcbeec283fad6b6f62541078f9262f00894f080164f924051beb5b'
RELEASE = dict(SOURCE='c84b347c01184a3dbbba8d80ca5927938fd53df8',
               TREE='4d8f8d3e77996feb57293fb7e82d51b2f4163dee',
               BUILDER='b594cfb14e521227debcc96c226199a3a5ab37c4',
               RUNTIME_SHA256='9ebe719a70107be986e2eee91edf9c30c4ab38beaea1dabac0bc8c7b0b903a41',
               RUNTIME_BYTES=668464, PHYSICAL_SHA256=CONTRACT)


class PhysicalRelease(unittest.TestCase):
    """Verify recorded public byte sequences without claiming a fresh run."""
    def test_exact_release(self):
        blob = (HERE/'g09-native17-physical-pins.json').read_bytes()
        script = (HERE/'launch_stock_gpu_g09.sh').read_bytes()
        self.assertEqual(binding.sha(blob), CONTRACT)
        self.assertEqual((len(script), binding.sha(script)), (30038, SCRIPT))
        with patch.multiple(launch, **RELEASE):
            regenerated = launch.generate(launch.BASE.read_bytes(), blob, CONTRACT)
        self.assertEqual(script, regenerated)
        self.assertEqual(launch.argv(script.decode('ascii')), fixtures.argv())
        self.assertNotIn(b'unresolved_contract', script)

    def test_missing_or_changed_receipt(self):
        blob = (HERE/'g09-native17-physical-pins.json').read_bytes()
        originals = json.loads(blob, object_pairs_hook=binding.pairs)
        self.assertEqual(len(originals['controls']), 6)
        with patch.multiple(launch, **RELEASE):
            for idx in range(6):
                tampered = json.loads(blob)
                tampered['controls'][idx]['status'] = 1
                shortened = dict(originals, controls=originals['controls'][:idx])
                for case in (tampered, shortened):
                    raw = (json.dumps(case, indent=2)+'\n').encode()
                    digest = binding.sha(raw)
                    with self.subTest(index=idx, rows=len(case['controls'])), \
                         patch.object(launch, 'PHYSICAL_SHA256', digest), \
                         self.assertRaises(ValueError):
                        launch.generate(launch.BASE.read_bytes(), raw, digest)

    def test_independent_reader(self):
        cfg = json.loads((HERE/'reader-sources.template.json').read_bytes(),
                         object_pairs_hook=binding.pairs)
        cfg.update(observer_sha256='51a2a74fb34e081703cd69869370bf60786fdb3e4b673059d727ded2c4d639e1', native17_sha256=RELEASE['RUNTIME_SHA256'], launcher_sha256=SCRIPT)
        raw = (json.dumps(cfg, indent=2)+'\n').encode('ascii')
        self.assertEqual(binding.sha(raw), '12275d1063b47b7be113784264d8751f0b93cf063cdceca4127a4c92c7e375ea')
        with tempfile.TemporaryDirectory() as root:
            contract = Path(root)/'source.json'
            contract.write_bytes(raw)
            receipt = seal.freeze(contract, binding.sha(raw), HERE, Path(root)/'frozen')
            self.assertEqual(len(receipt['files']), 12)
            self.assertEqual(receipt['files']['verify_physical_g09.py'],
                             'eb1a88cc651de56c4dcb5f4bc857091ddd288fb7a6febe8fff94f97475eb4f7f')
