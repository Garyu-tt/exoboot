"""G08 interface and release replay. No shell, active binding or device I/O."""
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import verify_g08_prefix as prefix
import verify_g08_client_interval as interval
import verify_g08_readiness as ready
import g08_binding as binding
import g08_fixtures as fixtures
import g08_templates as templates
import collect_g08_capture as capture
import make_g08 as guest
import make_g08_sender as sender
import prepare_panel
import make_launcher as launch
import seal_g08_reader as seal

HERE = Path(__file__).resolve().parent
CONTRACT = '27a0dccdf66db20deb7195400f5a52a237dfb059f28dff96c6a2aa6d2ff8a63d'
SCRIPT = '266e9e30b31a1b08133f851a7c0ecb68524bb52809ac1a9826800e86e76a764a'
RELEASE = dict(SOURCE='19768100914f53e569cf37faef57a68dd1af2186',
               TREE='01722923785318ffa17320880594a278dbf4f7df',
               BUILDER='b594cfb14e521227debcc96c226199a3a5ab37c4',
               RUNTIME_SHA256='5aae28fdfff8ece7a8df532ff42dfe7629805d976da552807aa1f995d9b23a51',
               RUNTIME_BYTES=668464, PHYSICAL_SHA256=CONTRACT)


class PhysicalRelease(unittest.TestCase):
    """Verify recorded public byte sequences without claiming a fresh run."""
    def test_exact_release(self):
        blob = (HERE/'g08-native16-physical-pins.json').read_bytes()
        script = (HERE/'launch_stock_gpu_g08.sh').read_bytes()
        self.assertEqual(binding.sha(blob), CONTRACT)
        self.assertEqual((len(script), binding.sha(script)), (24455, SCRIPT))
        with patch.multiple(launch, **RELEASE):
            regenerated = launch.generate(launch.BASE.read_bytes(), blob, CONTRACT)
        self.assertEqual(script, regenerated)
        self.assertEqual(launch.argv(script.decode('ascii')), fixtures.argv())
        self.assertNotIn(b'unresolved_contract', script)

    def test_missing_or_changed_receipt(self):
        blob = (HERE/'g08-native16-physical-pins.json').read_bytes()
        originals = json.loads(blob, object_pairs_hook=binding.pairs)
        self.assertEqual(len(originals['controls']), 5)
        with patch.multiple(launch, **RELEASE):
            for idx in range(5):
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
        cfg.update(native16_sha256=RELEASE['RUNTIME_SHA256'], launcher_sha256=SCRIPT)
        raw = (json.dumps(cfg, indent=2)+'\n').encode('ascii')
        self.assertEqual(binding.sha(raw), '5637ef631e597fd4669851ab4628c425fe00a6c5aa9da03209095a07221cd8e2')
        with tempfile.TemporaryDirectory() as root:
            contract = Path(root)/'source.json'
            contract.write_bytes(raw)
            receipt = seal.freeze(contract, binding.sha(raw), HERE, Path(root)/'frozen')
            self.assertEqual(len(receipt['files']), 12)
            self.assertEqual(receipt['files']['verify_physical_g08.py'],
                             'd375c42914d99e54753cd9349521ce0b9dc53ec720da45eefecf4f6d628416c6')


class Interfaces(unittest.TestCase):
    def test_templates_are_unbound(self):
        template = HERE/'binding.template.json'
        obj = json.loads(template.read_bytes(), object_pairs_hook=binding.pairs)
        self.assertEqual(obj, dict.fromkeys(binding.IDENTITY + binding.SERVER + binding.HASHES))
        with self.assertRaises(ValueError):
            binding.load(template)
        config = HERE/'proof.template.json'
        cfg = json.loads(config.read_bytes(), object_pairs_hook=binding.pairs)
        self.assertEqual(cfg, dict(schema='p1-g08-offline-proof-v1', binding=None, supervisor_pid=None,
                                   observer_identity_sha256=None, anchors=dict.fromkeys(prefix.STAGES)))
        with self.assertRaises(ValueError):
            prefix.configuration(config)

    def test_workload(self):
        raw = fixtures.argv()
        self.assertEqual((len(raw), binding.sha(raw)), (773, prefix.ARGV))
        args = raw[:-1].split(b'\0')
        self.assertEqual(args[4], binding.RUNTIME.encode())
        self.assertEqual(args[7], b'1280')
        for flag in (b'--installed1280', b'--graphics-boot-budget', b'--max-calls=1650000',
                     b'--progress=8000000', b'--gpu-output=720x1280:90'):
            self.assertEqual(args.count(flag), 1)
        self.assertFalse(any(arg.startswith((b'--disk-cow', b'--net-user', b'--profile16'))
                             for arg in args))
        self.assertEqual(binding.SAMPLE, '/run/p0/p1-stock-gpu-g08-01/sample-g08')
        self.assertEqual(prefix.BASE,'http://172.31.0.2:26416')
        self.assertIn(capture.DISK, prefix.PROFILE)
        self.assertEqual(guest.CPIO,'4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3')
        self.assertEqual(binding.sha(sender.G03.read_bytes()),sender.OLD)
        self.assertEqual(binding.sha((HERE/'g08_phase.awk').read_bytes()),sender.AWK)
        for name in templates.PINS:
            templates.prior(name)

    def test_five_commands(self):
        path = HERE/'payloads.json'
        raw = path.read_bytes()
        self.assertEqual(binding.sha(raw),'d6f243676e5ac7ddf8fca59153ecf0be770dd61f53910dfb501d903c4b760e67')
        files = json.loads(raw, object_pairs_hook=binding.pairs)
        phases = {'readiness':ready.ECHOES['readiness'], 'xsetup':ready.ECHOES['setup'],
                  'xorg-start':ready.ECHOES['start'], 'status':binding.STATUS,
                  'clients':interval.CLIENTS}
        self.assertEqual(set(files), {n+'.txt' for n in phases} |
                         {'readiness.sh','xorg.sh','SHA256SUMS','source.diff'})
        for name, (size, digest) in phases.items():
            self.assertEqual(files[name+'.txt'], dict(bytes=size,sha256=digest))
        status = guest.status_command().encode('ascii')
        self.assertEqual((len(status), binding.sha(status)), ready.ECHOES['status'])
        self.assertEqual(guest.N, binding.NONCE)
        self.assertEqual(capture.NONCE, binding.NONCE)
        self.assertEqual(guest.T, '/run/g08')
        self.assertEqual(capture.FIXTURE, prefix.N)
        self.assertNotEqual(capture.FIXTURE, binding.NONCE)
        self.assertNotIn(binding.NONCE, binding.STALE_NONCES)
        if 'G08_PAYLOAD_DIR' in os.environ:
            root = Path(os.environ['G08_PAYLOAD_DIR'])
            for name, seal in files.items():
                data = (root/name).read_bytes()
                self.assertEqual(dict(bytes=len(data),sha256=binding.sha(data)), seal)
                if name.endswith('.txt'):
                    self.assertTrue(data.endswith(b'\n') and data.count(b'\n') == 1 and
                                    len(data) <= 800)
                    if name == 'xsetup.txt':
                        # The phase guard consumes the nonce-bearing readiness result.
                        # Setup itself pins the new RAM script and path.
                        self.assertIn(files['xorg.sh']['sha256'].encode(),data)
                        self.assertIn(guest.T.encode(),data)
                    else:
                        self.assertIn(binding.NONCE.encode(),data)

    def test_panel_and_interval(self):
        with tempfile.TemporaryDirectory() as root:
            out = Path(root)/'analyzer'
            prepare_panel.generate(out)
            data = (out/'panel_geometry.py').read_bytes()
            self.assertIn(b'G02 original Ubuntu Xorg / virtio_gpu  '+binding.NONCE.encode(),data)
            self.assertTrue(all(n.encode() not in data for n in binding.STALE_NONCES))
            source = (HERE/'coordinates/marker_source.py').read_bytes()
            self.assertIn(binding.sha(data).encode(),source)
            self.assertIn(binding.ARGV.encode(),source)
            self.assertIn(binding.SAMPLE.encode(),source)
            self.assertIn(binding.RUNTIME.encode(),source)


if __name__ == '__main__':
    unittest.main()
