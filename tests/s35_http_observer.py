#!/usr/bin/env python3
"""S35 identity/configuration controls with the existing in-memory HTTP fixture."""
import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    value = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(value)
    return value


s35 = load('s35', ROOT / 'tools/p1/observe_s35_http.py')
fixture = load('s34_fixture', ROOT / 'tests/s34_http_observer.py')
fixture.observer.BASE_URL = s35.BASE_URL
CONFIG = {'schema': 'p1-s35-http-identity-v1', 'runner_pid': 43210,
          'runner_starttime': 9999999, 'start_utc': '2026-12-19T13:59:00Z',
          'host_boot_id': s35.BOOT}


class Checks(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.config = self.root / 'identity.json'
        self.config.write_text(json.dumps(CONFIG) + '\n')

    def test_unresolved_and_invalid_identity_before_output_or_transport(self):
        for changed in ({'runner_pid': 'REQUIRED'}, {'runner_starttime': 'REQUIRED'},
                        {'start_utc': 'REQUIRED'}, {'runner_pid': True}, {'runner_pid': 1},
                        {'host_boot_id': 'wrong'}, {'start_utc': '2026-12-19T02:08:47Z'},
                        {'start_utc': '2026-02-30T13:59:00Z'}, {'url': 'http://example.invalid'}):
            with self.subTest(changed=changed):
                self.config.write_text(json.dumps(CONFIG | changed))
                transport = fixture.Transport()
                with self.assertRaises(ValueError):
                    s35.observe(self.root / 'must-not-exist', self.config, opener=transport)
                self.assertFalse((self.root / 'must-not-exist').exists())
                self.assertEqual(transport.calls, [])
        self.config.write_text(json.dumps(CONFIG)[:-1] + ',"runner_pid":43210}')
        with self.assertRaisesRegex(ValueError, 'duplicate'):
            s35.configuration(self.config)

    def test_s35_identity_and_fixed_endpoint_with_original_reader(self):
        files = fixture.inputs()
        files.update({'runner-pid': b'43210\n',
                      'runner-start.stat': fixture.stat(start=9999999).replace(b'31202', b'43210', 1),
                      'start.utc': b'2026-12-19T13:59:00Z\n'})
        transport = fixture.Transport(files)
        result = s35.observe(self.root / 'observations', self.config, opener=transport)
        self.assertTrue(result['validated'])
        self.assertEqual(result['expected_identity'], {k: v for k, v in CONFIG.items() if k != 'schema'})
        contract = json.loads((Path(result['observation_dir']) / 's35-contract.json').read_text())
        self.assertEqual(contract['base_url'], 'http://172.31.0.2:26388')
        self.assertEqual(contract['identity_sha256'], hashlib.sha256(self.config.read_bytes()).hexdigest())
        self.assertTrue(all(method in ('HEAD', 'GET') for _, method, _ in transport.calls))

    def test_predecessor_identity_is_refused(self):
        result = s35.observe(self.root / 'observations', self.config, opener=fixture.Transport())
        self.assertFalse(result['validated'])
        self.assertIn('runner PID differs', result['error'])

    def test_changed_module_is_not_executed(self):
        (self.root / s35.READER).write_text('raise RuntimeError("must not execute")\n')
        with self.assertRaisesRegex(ValueError, 'SHA256 mismatch'):
            s35.module(s35.READER, self.root)

    def test_owned_config_binding_and_loop_bounds(self):
        wrapper = b'owned fixture wrapper\n'
        (self.root / 'observer.py').write_bytes(wrapper)
        raw = self.config.read_bytes()
        launch = {'schema': 'p1-s35-observation-loop-v1', 'identity_sha256': s35.digest(raw),
                  'observer_sha256': s35.digest(wrapper), 'module_sha256': s35.MODULES,
                  'base_url': s35.BASE_URL,
                  'interval_seconds': 60, 'max_observations': 240, 'wall_seconds': 14400}
        with self.assertRaisesRegex(ValueError, 'contract is missing'):
            s35.bound_launch(self.root, self.config, raw, required=True)
        (self.root / 'launch.json').write_text(json.dumps(launch))
        s35.bound_launch(self.root, self.config, raw)
        with self.assertRaisesRegex(ValueError, 'contract changed'):
            s35.bound_launch(self.root, self.config, raw + b' ')
        self.assertEqual((s35.INTERVAL, s35.MAX_CALLS, s35.WALL), (60, 240, 14400))


if __name__ == '__main__':
    unittest.main()
