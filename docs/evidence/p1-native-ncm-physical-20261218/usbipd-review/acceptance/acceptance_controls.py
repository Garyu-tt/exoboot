#!/usr/bin/env python3
"""Independent temporary-file controls; no hardware/process/network calls."""
import datetime
import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
from unittest.mock import patch

SOURCE = Path(__file__).with_name('accept_usbipd_transport_reviewed.py')
RESULT = Path(__file__).with_name('acceptance-control-result.json')
DATA = b'network bytes from the independently expected artifact\n' * 13
EXPECTED_SHA = hashlib.sha256(DATA).hexdigest()


def load():
    spec = importlib.util.spec_from_file_location('accept_review', SOURCE)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def write(path, value):
    path.write_text(json.dumps(value), encoding='utf-8')


class Fixture:
    def __init__(self, path):
        path.mkdir()
        self.module = load()
        self.folder = path / 'attempt'; self.folder.mkdir()
        self.session = path / 'capture'; self.session.mkdir()
        self.plan = dict(nonce='8'*32, serial_number='NXV-2889FE3E-2FFA0E',
                         host_boot_id='6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6',
                         instance_id=r'USB\VID_0955&PID_7020\NXV-2889FE3E-2FFA0E')
        self.guard = dict(phase='waiting-for-proof', nonce=self.plan['nonce'])
        self.state = dict(phase='connected', serial_number=self.plan['serial_number'],
                          port='/dev/ttyACM0', updated_utc=datetime.datetime.now(
                              datetime.timezone.utc).isoformat())
        self.rx = (b'echo of command with escaped newlines\r\n' +
                   ('__WSL_NCM_SERIAL_PROOF_' + self.plan['nonce'] + '__\r\n' +
                    self.plan['host_boot_id'] + '\r\n').encode())
        self.save()
        (self.session / 'received.bin').write_bytes(self.rx)
        (self.folder / 'network-proof.tgz').write_bytes(DATA)

    def save(self):
        write(self.folder / 'plan.json', self.plan)
        write(self.folder / 'status.json', self.guard)
        write(self.session / 'status.json', self.state)

    def run(self, size=len(DATA), digest=EXPECTED_SHA):
        return self.module.accept(self.folder, self.session, size, digest)


def main():
    cases = []
    with tempfile.TemporaryDirectory(prefix='usbipd-accept-no-device.') as raw:
        root = Path(raw)
        def fixture(name): return Fixture(root / name)
        def refused(name, change):
            f = fixture(name); change(f)
            try: f.run()
            except Exception as error: failure = repr(error)
            else: raise AssertionError((name, 'unexpected acceptance'))
            assert not (f.folder / 'retain.json').exists(), (name, failure)
            cases.append(dict(case=name, passed=True, error=failure, retain_exists=False))

        f = fixture('positive-crlf-exact-proof')
        accepted = f.run()
        receipt_raw = (f.folder / 'acceptance.json').read_bytes()
        receipt = json.loads(receipt_raw)
        retention = json.loads((f.folder / 'retain.json').read_bytes())
        assert receipt['acm_verified'] and receipt['data_verified']
        assert receipt['transfer_sha256'] == EXPECTED_SHA
        assert (f.folder / 'serial-proof.bin').read_bytes() == f.rx
        assert retention == dict(nonce=f.plan['nonce'], proof_sha256=hashlib.sha256(receipt_raw).hexdigest())
        assert accepted['acceptance_sha256'] == retention['proof_sha256']
        assert not list(f.folder.glob('*.pending'))
        cases.append(dict(case='positive-crlf-exact-proof', passed=True,
                          acceptance_sha256=accepted['acceptance_sha256']))

        for key, value in [('phase', 'restored'), ('nonce', '1'*32)]:
            def change(f, key=key, value=value):
                f.guard[key] = value; f.save()
            refused('wrong-guard-' + key, change)
        for key, value in [('phase', 'disconnected-or-error'), ('serial_number', 'OTHER'),
                           ('port', 'COM3')]:
            def change(f, key=key, value=value):
                f.state[key] = value; f.save()
            refused('wrong-capture-' + key, change)
        for name, delta in [('stale-capture', -30), ('future-capture', 30)]:
            def change(f, delta=delta):
                f.state['updated_utc'] = (datetime.datetime.now(datetime.timezone.utc) +
                                         datetime.timedelta(seconds=delta)).isoformat(); f.save()
            refused(name, change)
        refused('command-echo-only', lambda f: (f.session / 'received.bin').write_bytes(
            ('printf "\\n__WSL_NCM_SERIAL_PROOF_' + f.plan['nonce'] + '__\\n"; cat /proc/sys/kernel/random/boot_id\r\n').encode()))
        refused('wrong-proof-nonce', lambda f: (f.session / 'received.bin').write_bytes(
            f.rx.replace(f.plan['nonce'].encode(), b'0'*32)))
        refused('wrong-proof-boot', lambda f: (f.session / 'received.bin').write_bytes(
            f.rx.replace(f.plan['host_boot_id'].encode(), b'wrong-boot')))
        refused('same-length-network-corruption', lambda f: (f.folder / 'network-proof.tgz').write_bytes(
            bytes([DATA[0] ^ 1]) + DATA[1:]))
        refused('short-network', lambda f: (f.folder / 'network-proof.tgz').write_bytes(DATA[:-1]))
        refused('malformed-status-json', lambda f: (f.session / 'status.json').write_bytes(b''))
        refused('missing-received-file', lambda f: (f.session / 'received.bin').unlink())
        for name in ['serial-proof.bin', 'acceptance.json']:
            def change(f, name=name): (f.folder / name).write_bytes(b'prior evidence')
            refused('prior-' + name, change)

        f = fixture('prior-retain-preserved')
        old = b'old receipt must not be changed'
        (f.folder / 'retain.json').write_bytes(old)
        try: f.run()
        except ValueError: pass
        else: raise AssertionError('prior retain accepted')
        assert (f.folder / 'retain.json').read_bytes() == old
        assert not (f.folder / 'acceptance.json').exists()
        cases.append(dict(case='prior-retain-preserved', passed=True))

        # Fail at each publication phase. Even a fully written acceptance file
        # cannot retain while the final retain.json commit point is absent.
        for op in ['fsync', 'link']:
            for ordinal in range(1, 4):
                name = f'{op}-failure-publication-{ordinal}'
                f = fixture(name)
                original = getattr(f.module.os, op)
                calls = [0]
                def failing(*args, original=original, **kwargs):
                    calls[0] += 1
                    if calls[0] == ordinal: raise OSError('injected I/O refusal')
                    return original(*args, **kwargs)
                with patch.object(f.module.os, op, failing):
                    try: f.run()
                    except OSError as error: failure = repr(error)
                    else: raise AssertionError((name, 'unexpected success'))
                assert not (f.folder / 'retain.json').exists(), name
                cases.append(dict(case=name, passed=True, error=failure, retain_exists=False))

        f = fixture('publish-no-clobber-race')
        destination = f.folder / 'arbitrary.json'
        original_link = f.module.os.link
        def concurrent_link(source, target):
            Path(target).write_bytes(b'other writer')
            return original_link(source, target)
        with patch.object(f.module.os, 'link', concurrent_link):
            try: f.module.publish(destination, b'candidate')
            except FileExistsError: pass
            else: raise AssertionError('concurrent file was overwritten')
        assert destination.read_bytes() == b'other writer'
        cases.append(dict(case='publish-no-clobber-race', passed=True))

    result = dict(source=str(SOURCE.name), source_sha256=hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
                  hardware_invocations=0, tests=len(cases), passed=sum(x['passed'] for x in cases), cases=cases)
    RESULT.write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps(result))


if __name__ == '__main__': main()
