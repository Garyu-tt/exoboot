"""G10 offline interface replay. No shell, active binding or device I/O."""
import ast
import json
import os
from pathlib import Path
import unittest

import verify_g10_prefix as prefix
import verify_g10_client_interval as interval
import verify_g10_readiness as ready
import g10_binding as binding
import g10_fixtures as fixtures
import g10_templates as templates
import collect_g10_capture as capture
import make_g10 as guest
import make_g10_sender as sender
import make_launcher as launch
import seal_g10_reader as seal

HERE = Path(binding.__file__).resolve().parent


def constants(raw, names):
    """Read literal geometry metadata without importing the font or a bound reader."""
    return {stmt.targets[0].id: ast.literal_eval(stmt.value)
            for stmt in ast.parse(raw).body if isinstance(stmt, ast.Assign)
            and len(stmt.targets) == 1 and isinstance(stmt.targets[0], ast.Name)
            and stmt.targets[0].id in names}


class Interfaces(unittest.TestCase):
    def test_templates_are_unbound(self):
        template = HERE/'binding.template.json'
        obj = json.loads(template.read_bytes(), object_pairs_hook=binding.pairs)
        self.assertEqual(obj, dict.fromkeys(binding.IDENTITY + binding.SERVER + binding.HASHES))
        with self.assertRaises(ValueError):
            binding.load(template)
        config = HERE/'proof.template.json'
        cfg = json.loads(config.read_bytes(), object_pairs_hook=binding.pairs)
        self.assertEqual(cfg, dict(schema='p1-g10-offline-proof-v1', binding=None, supervisor_pid=None,
                                   observer_identity_sha256=None, anchors=dict.fromkeys(prefix.STAGES)))
        with self.assertRaises(ValueError):
            prefix.configuration(config)

    def test_workload(self):
        raw = fixtures.argv()
        self.assertEqual((len(raw), binding.sha(raw)), (779, prefix.ARGV))
        preview = launch.generate(launch.BASE.read_bytes())
        self.assertIn(b'G10_REFUSED unresolved_contract', preview)
        self.assertEqual(raw, launch.argv(preview.decode('ascii')))
        self.assertEqual(prefix.ARGV, launch.G10_ARGV)
        self.assertEqual(prefix.ARGV, seal.ARGV)
        self.assertEqual(launch.END, prefix.G09_CLOSED)
        self.assertEqual(launch.G09_PROOF, binding.G09_TERMINAL_SHA)
        self.assertEqual({launch.RUNNER, launch.SUPERVISOR, launch.MONITOR, launch.SERVER}, binding.G09_PIDS)
        args = raw[:-1].split(b'\0')
        self.assertEqual(args[4], binding.RUNTIME.encode())
        self.assertEqual(args[7], b'1280')
        for flag in (b'--installed1280', b'--graphics-boot-budget', b'--max-calls=1650000',
                     b'--progress=8000000', b'--gpu-output=720x1280:0:wide-y'):
            self.assertEqual(args.count(flag), 1)
        self.assertFalse(any(arg.startswith((b'--disk-cow', b'--net-user', b'--profile16'))
                             for arg in args))
        self.assertEqual(binding.SAMPLE, '/run/p0/p1-stock-gpu-g10-01/sample-g10')
        self.assertEqual(prefix.BASE,'http://172.31.0.2:26418')
        self.assertIn(capture.DISK, prefix.PROFILE)
        self.assertEqual(guest.CPIO,'4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3')
        self.assertEqual(binding.sha(sender.G03.read_bytes()),sender.OLD)
        self.assertEqual(binding.sha((HERE/'g10_phase.awk').read_bytes()),sender.AWK)
        for name in templates.PINS:
            templates.prior(name)

    def test_five_commands(self):
        path = HERE/'payloads.json'
        raw = path.read_bytes()
        self.assertEqual(binding.sha(raw),'9d7216ab239a16e97d4937d6ceb03c85b45fc84dc3fa378863900b293a8a0115')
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
        self.assertEqual(guest.T, '/run/g10')
        self.assertEqual(capture.FIXTURE, prefix.N)
        self.assertNotEqual(capture.FIXTURE, binding.NONCE)
        self.assertNotIn(binding.NONCE, binding.STALE_NONCES)
        if 'G10_PAYLOAD_DIR' in os.environ:
            root = Path(os.environ['G10_PAYLOAD_DIR'])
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

    def test_virtual_readback_and_interval(self):
        seals = {
            'marker_source.py': 'f883a50f979942ce3ad09f97ab117ff8eb5ce7da152ed64003087306a1cf877b',
            'test_marker.py': 'fcad2d3f8ce2141433a460d41d8fdad5a992d4bc2333ed5050032f97554fb140',
            'readback_geometry.py': '21f34b4f17fd87987aba0825dad2b7b5a032ddcec819610db5eec19e4ed6f035',
            'interval_fixture_check.py': '59853ffe642b8bd7185d57b60d0d3f490bcbbdbb3beaaac426babefef2262a5d',
        }
        files = {}
        for name, digest in seals.items():
            path = HERE/'coordinates'/name
            self.assertTrue(path.is_file() and not path.is_symlink() and path.stat().st_size <= 65536)
            files[name] = path.read_bytes()
            self.assertEqual(binding.sha(files[name]), digest)
        marker = constants(files['marker_source.py'], {'PREFIX','NAMES','EXPECTED'})
        self.assertEqual(marker['PREFIX'], 'G02 original Ubuntu Xorg / virtio_gpu  ')
        self.assertEqual(marker['NAMES'][marker['EXPECTED']['wide-y']], 'mirror_top_bottom')
        self.assertTrue(all(n.encode() not in files['marker_source.py']
                            for n in (binding.NONCE, *binding.STALE_NONCES)))
        names = {'MARKER','ARGV','READER','SAMPLE','RUNTIME','BOOT','VIEW','OPEN','SOURCES'}
        join = constants(files['readback_geometry.py'], names)
        self.assertEqual(join['MARKER'], seals['marker_source.py'])
        self.assertEqual(join['READER'], capture.READER_SHA)
        self.assertEqual(join['SOURCES'], {seal.READER, *seal.MODULES})
        self.assertEqual(join['ARGV'], binding.ARGV)
        self.assertEqual(join['SAMPLE'], binding.SAMPLE)
        self.assertEqual(join['RUNTIME'], binding.RUNTIME)
        self.assertEqual(join['BOOT'], launch.BOOT)
        self.assertIn(join['VIEW'], prefix.PROFILE)
        self.assertIn(join['OPEN'], prefix.PROFILE)
        self.assertIn('virtual=1280x720 flip_y=1', join['VIEW'])
        self.assertIn('native=720x1280 guest=1280x720 rotation=0', join['OPEN'])
        self.assertIn(b"expected='wide-y'", files['readback_geometry.py'])


if __name__ == '__main__':
    unittest.main()
