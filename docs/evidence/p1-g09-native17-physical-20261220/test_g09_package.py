"""G09 offline interface replay. No shell, active binding or device I/O."""
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import verify_g09_prefix as prefix
import verify_g09_client_interval as interval
import verify_g09_readiness as ready
import g09_binding as binding
import g09_fixtures as fixtures
import g09_templates as templates
import collect_g09_capture as capture
import make_g09 as guest
import make_g09_sender as sender
import prepare_panel
import seal_g09_reader as seal

HERE = Path(__file__).resolve().parent
class Interfaces(unittest.TestCase):
    def test_templates_are_unbound(self):
        template = HERE/'binding.template.json'
        obj = json.loads(template.read_bytes(), object_pairs_hook=binding.pairs)
        self.assertEqual(obj, dict.fromkeys(binding.IDENTITY + binding.SERVER + binding.HASHES))
        with self.assertRaises(ValueError):
            binding.load(template)
        config = HERE/'proof.template.json'
        cfg = json.loads(config.read_bytes(), object_pairs_hook=binding.pairs)
        self.assertEqual(cfg, dict(schema='p1-g09-offline-proof-v1', binding=None, supervisor_pid=None,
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
        self.assertEqual(binding.SAMPLE, '/run/p0/p1-stock-gpu-g09-01/sample-g09')
        self.assertEqual(prefix.BASE,'http://172.31.0.2:26417')
        self.assertIn(capture.DISK, prefix.PROFILE)
        self.assertEqual(guest.CPIO,'4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3')
        self.assertEqual(binding.sha(sender.G03.read_bytes()),sender.OLD)
        self.assertEqual(binding.sha((HERE/'g09_phase.awk').read_bytes()),sender.AWK)
        for name in templates.PINS:
            templates.prior(name)

    def test_five_commands(self):
        path = HERE/'payloads.json'
        raw = path.read_bytes()
        self.assertEqual(binding.sha(raw),'2a8720bf4e131d416de97df978c0c27a1e343eaa3d844c48106fe4204b91c7b4')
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
        self.assertEqual(guest.T, '/run/g09')
        self.assertEqual(capture.FIXTURE, prefix.N)
        self.assertNotEqual(capture.FIXTURE, binding.NONCE)
        self.assertNotIn(binding.NONCE, binding.STALE_NONCES)
        if 'G09_PAYLOAD_DIR' in os.environ:
            root = Path(os.environ['G09_PAYLOAD_DIR'])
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
