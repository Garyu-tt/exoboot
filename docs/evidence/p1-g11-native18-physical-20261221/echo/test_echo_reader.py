#!/usr/bin/env python3
"""Synthetic serial and archives. Optional approved setup literal is data only."""
import argparse
import json
import os
from pathlib import Path
import shlex
import sys
import tempfile
import types
import unittest
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import derive_echo_reader as d

TESTS = {
    'proof.template.json': 'fe4019c95a5c34dbe69cf74aa92b7c18ede719284bcbe944d578d978c4ce4ff7',
    'test_g11_proofs.py': 'a1f4c253bd5d440a3b75bb7d942ad02af5b557b1ddd2daaef1e5c6f81dda5ee3',
    'test_g11_reader.py': 'c7f153373c6fb9bb0b4579b627f97b5da852898b9d57ff298a8f68d716f7eb40',
    'test_g11_client_interval.py': '781ccf7e6868e43f9e53a09afd9f6d039b428c5cb89eb1b6c96bb4314c3be715',
    'test_g11_closed.py': '13d5673879f30d5b6b194af68a07f1bfe463a36fba818ff2983930b3f19e281a',
    'g11_interval_fixture.py': 'b70c1e3fd93f2890f84e5fe25a6e299c371ee6996ad153e8df75e82f0e78277b',
}
SETUP = '7d066f5f6188f7a8967e7481e4b7a4eafea8ba15130a2ab77a393f19fe3406da'
TAIL = b'G11_XORG_""SEALED)'
REAL = b'G11_XORG_SEALED\r\n'
PREFIX = '1c58dc2912bd9c5a850cecb7ddb5dffb65317e973f72d8c52c8c9fac256be7f7'


def literal(path):
    if path is None:
        return b'X'*780 + TAIL + b'\n'
    # Parse the single assignment as inert POSIX words. Never evaluate shell text.
    with path.open('rb') as src:
        line, = [x for x in src if TAIL in x]
    token, = [x.encode('ascii') for x in shlex.split(line.decode('ascii')) if x.endswith(TAIL.decode())]
    d.need(token[:-798].endswith(b'='))
    data = token[-798:] + b'\n'
    d.need(len(data) == 799 and d.sha(data) == SETUP)
    return data


def prepare(release, root):
    template = json.loads(d.pinned(release/'reader-sources.template.json', d.TEMPLATE))
    for k in ('native18_sha256', 'launcher_sha256', 'observer_sha256'):
        template[k] = d.sha(('SYNTHETIC ONLY: '+k).encode())
    raw = json.dumps(template, indent=2).encode()
    contract = root/'synthetic.json'
    d.write(contract, raw)
    dest = root/'new'
    report = d.derive(release, contract, d.sha(raw), dest)
    d.need((dest/'reader-sources.json').read_bytes() == raw.replace(d.OLD.encode(), d.NEW.encode()))
    d.need(report['frozen']['files'][d.COLLECTOR] == d.NEW)
    for name, pin in TESTS.items():
        d.write(dest/'reader'/name, d.pinned(release/name, pin))
    sys.path.insert(0, str(dest/'reader'))
    return contract, raw


def run(release, exoboot_root, literal_source, root, focused=False):
    os.environ['EXOBOOT_ROOT'] = str(exoboot_root.resolve())
    command = literal(literal_source)
    contract, raw = prepare(release, root)
    import verify_g11_closed as closed
    import test_g11_proofs as phase
    import test_g11_client_interval as iv
    import test_g11_closed as archive

    c, x, interval = phase.c, phase.v, iv.v
    d.need(closed.interval.capture is c and closed.collection.capture is c and c._SETUP_PREFIX_SHA == PREFIX)
    d.need(c.binding.PAYLOADS['xsetup'] == SETUP and x.ECHOES['setup'] == (799, SETUP))
    legacy = types.ModuleType('legacy')
    exec(compile(d.pinned(release/d.COLLECTOR, d.OLD), 'legacy', 'exec'), vars(legacy))
    original = phase.Chain.setUp

    def wrapped(self):
        original(self)
        # 20-column prompt, then 60 input columns, then nine full 80-column rows.
        parts = [command[:60]] + [command[i:i+80] for i in range(60, 780, 80)]
        wire = b'\r\r\n'.join(parts + [TAIL]) + b'\r\n' + REAL + phase.PROMPT
        missing = 1120 - self.ready.count(b'\n')
        size = 67385 - len(self.ready) - len(wire)
        n, extra = divmod(size, missing)
        pad = (b'z'*(n-2) + b'\r\n')*(missing-extra) + (b'z'*(n-1)+b'\r\n')*extra
        for key in ('prompt','started','ready'):
            setattr(self, key, pad + getattr(self, key))
        self.prefix = self.ready + wire
        self.assertEqual(len(self.prefix), 67385)
        self.assertEqual(self.prefix.count(b'\n'), 1132)
        self.assertNotEqual(d.sha(self.prefix), PREFIX)
        for key in ('manifests','dispatch','pending','ok'):
            setattr(self, key, self.prefix + getattr(self,key).split(REAL + phase.PROMPT, 1)[1])
        self.sizes = dict(prompt=len(self.prompt), readiness=len(self.ready))
        self.patch(patch.dict(x.ECHOES, {'setup': (799, d.sha(command))}))
        if not literal_source:
            self.patch(patch.dict(c.binding.PAYLOADS, {'xsetup': d.sha(command)}))
        self.patch(patch.object(c, '_SETUP_PREFIX_SHA', d.sha(self.prefix)))

    class Cases(phase.Chain):
        # Only the targeted cases below run. Reuse the public synthetic fixture.
        def test_difference(self):
            data = self.ok + b'clients\r\n' + interval.SEALS + iv.t.SERIAL
            before = d.sha(data)
            with self.assertRaisesRegex(ValueError, 'missing or repeated G11_XORG_'):
                legacy.guest_evidence(data)
            with patch.object(c, '_SETUP_PREFIX_SHA', PREFIX), self.assertRaisesRegex(ValueError, 'prefix'):
                c.guest_evidence(data)
            self.assertEqual(c._setup_echo_tail(data), 1130)
            self.assertEqual(x.echo(self.prefix[len(self.ready):], 'setup'), REAL + phase.PROMPT)
            self.assertEqual(x.transcript(self.ok, 'ready', self.sizes), 2)
            result = c.guest_evidence(data)
            self.assertEqual(result['xdpyinfo_status'], 0)
            self.assertFalse(result['xmessage_execution_verified'])
            self.assertEqual(d.sha(data), before)

        def test_prefix_and_response(self):
            data = self.ok + b'clients\r\n' + interval.SEALS + iv.t.SERIAL
            for i, bad in enumerate((
                    b'Z' + data[1:], data[:67384], data.replace(REAL,b''),
                    data.replace(REAL, REAL+REAL), data.replace(REAL, b'G11_XORG_BAD\r\n'),
                    data.replace(TAIL, TAIL+b'?'), data.replace(TAIL+b'\r\n', TAIL+b'\n'),
                    data.replace(TAIL+b'\r\n', TAIL+b'\r\r\n'),
                    data.replace(b'\r\r\n'+TAIL,b'\r\n'+TAIL),
                    data + REAL, data + TAIL+b'\r\n', data + b'G11_XORG_UNKNOWN\r\n',
                    data + b'G11_XORG_REFUSED\r\n', data + b'G02_STATUS_READY\r\n',
                    data + b'G10_XORG_SEALED\r\n', data + interval.SEALS, data + iv.t.SERIAL)):
                with self.subTest(case=i), self.assertRaises(ValueError):
                    c.guest_evidence(bad)

        def test_inner_guards_independent_of_prefix_pin(self):
            raw = self.prefix
            pos = len(self.ready)
            changes = [
                (pos, b'?'), (raw.rindex(b'\r\r\n'), b'!'),
                (raw.index(REAL), b'?'), (len(raw)-1, b'!'),
                (pos-len(phase.PROMPT), b'!'), (0, b'\n')]
            for i, (at, ch) in enumerate(changes):
                bad = raw[:at] + ch + raw[at+1:]
                with self.subTest(case=i), patch.object(c, '_SETUP_PREFIX_SHA', d.sha(bad)), self.assertRaises(ValueError):
                    c._setup_echo_tail(bad)
            with patch.dict(c.binding.PAYLOADS, {'xsetup': d.sha(b'unrelated')}), self.assertRaisesRegex(ValueError,'command'):
                c._setup_echo_tail(raw)

        def test_source_pins(self):
            with self.assertRaises(ValueError):
                d.derive(release, contract, d.sha(raw+b' '), root/'bad-pin')
            bad = raw.replace(d.OLD.encode(), d.NEW.encode())
            d.write(root/'bad-contract', bad)
            with self.assertRaises(ValueError):
                d.derive(release, root/'bad-contract', d.sha(bad), root/'foreign')
            with self.assertRaises(FileExistsError):
                d.derive(release, contract, d.sha(raw), root/'new')

    normal = unittest.TestSuite([iv.Interval('test_good'),
                                 archive.LocalArchive('test_optional_collection_full_recheck')])
    runner = unittest.TextTestRunner(verbosity=1)
    if not focused and not runner.run(normal).wasSuccessful():
        return False
    fresh = unittest.TestSuite(Cases(n) for n in vars(Cases) if n.startswith('test_'))
    if focused:
        fresh.addTest(iv.Interval('test_good'))
        fresh.addTest(archive.LocalArchive('test_optional_collection_full_recheck'))
    else:
        fresh.addTests(unittest.defaultTestLoader.loadTestsFromTestCase(iv.Interval))
        fresh.addTests(unittest.defaultTestLoader.loadTestsFromTestCase(archive.LocalArchive))
    with patch.object(phase.Chain, 'setUp', wrapped):
        success = runner.run(fresh).wasSuccessful()
    d.need(c._SETUP_PREFIX_SHA == PREFIX and c.binding.PAYLOADS['xsetup'] == SETUP)
    return success


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    p.add_argument('--release', type=Path, required=True)
    p.add_argument('--exoboot-root', type=Path, required=True)
    p.add_argument('--literal-source', type=Path)
    p.add_argument('--focused', action='store_true')
    args = p.parse_args()
    with tempfile.TemporaryDirectory(dir=HERE) as working:
        tempfile.tempdir = working
        ok = run(**vars(args), root=Path(working))
    raise SystemExit(0 if ok else 1)
