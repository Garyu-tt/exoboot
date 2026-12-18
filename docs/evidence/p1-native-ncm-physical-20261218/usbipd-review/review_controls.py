#!/usr/bin/env python3
"""No-device review controls: imported guard, fake usbipd, real evidence files."""
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace

SOURCE = Path(__file__).with_name('guarded_usbipd_final.py')
INSTANCE = r'USB\VID_0955&PID_7020\NXV-2889FE3E-2FFA0E'
GUID = '55f2482e-cbbf-4e16-a1f1-5d29957a57ac'
OUTPUT = Path(__file__).with_name('final-review-result.json')


def load():
    spec = importlib.util.spec_from_file_location('guard_review', SOURCE)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class Clock:
    def __init__(self): self.t = 0.0
    def monotonic(self): return self.t
    def sleep(self, duration): self.t += duration


class Fixture:
    def __init__(self, path):
        self.module = load()
        self.clock = Clock()
        self.module.time = self.clock
        self.folder = path / 'attempt'; self.folder.mkdir()
        self.session = path / 'capture'; self.session.mkdir()
        (self.session / 'commands').mkdir()
        self.plan = dict(usbipd='never-executed-usbipd', instance_id=INSTANCE,
                         busid='1-3', serial_session=str(self.session),
                         distribution='Ubuntu', ttl=600, nonce='a'*32,
                         other_devices=[])
        self.item = dict(InstanceId=INSTANCE, BusId='1-3', PersistedGuid=None,
                         IsForced=False, ClientIPAddress=None)
        self.commands = []
        self.capture_recoveries = []
        self.state_reads = 0
        self.state_hook = lambda: None
        self.module.put(self.folder / 'plan.json', self.plan)
        original_read = self.module.read
        def read(path):
            if path == self.session / 'status.json':
                return dict(phase='stopped' if (self.session / 'stop').exists() else 'connected',
                            port='COM3', updated_utc=self.module.now())
            return original_read(path)
        self.module.read = read
        self.module.command = self.command
        self.module.state = self.state
        self.module.restore_acm = lambda plan, folder: self.capture_recoveries.append('restored-verified-capture')

    def command(self, plan, folder, *args):
        self.commands.append(list(args))
        if args[0] == 'bind':
            self.item.update(PersistedGuid=GUID, IsForced=True)
        elif args[0] == 'attach':
            self.item['ClientIPAddress'] = '172.20.0.2'
        elif args[0] == 'unbind':
            assert args == ('unbind', '--guid', GUID), args
            self.item.update(BusId='1-3', PersistedGuid=None,
                             IsForced=False, ClientIPAddress=None)
        else:
            raise AssertionError(('unexpected mutation command', args))
        return SimpleNamespace(returncode=0, stdout='', stderr='')

    def state(self, plan, folder):
        self.state_reads += 1
        self.state_hook()
        return [copy.deepcopy(self.item)]

    def proof(self):
        accepted = dict(instance_id=INSTANCE, nonce=self.plan['nonce'],
                        acm_verified=True, data_verified=True)
        self.module.put(self.folder / 'acceptance.json', accepted)
        self.module.put(self.folder / 'retain.json',
                        dict(nonce=self.plan['nonce'], proof_sha256=hashlib.sha256(
                            (self.folder / 'acceptance.json').read_bytes()).hexdigest()))

    def run(self):
        self.module.run(self.folder)
        return self.module.read(self.folder / 'status.json')


def main():
    results = []
    with tempfile.TemporaryDirectory(prefix='usbipd-no-device-review.') as raw:
        root = Path(raw)
        def fixture(name):
            path = root / name; path.mkdir(); return Fixture(path)

        f = fixture('owned-guid-null-bus')
        f.item.update(BusId=None, PersistedGuid=GUID, IsForced=True)
        try:
            f.module.restore(f.plan, f.folder, GUID)
            error = None
        except RuntimeError as exc:
            error = str(exc)
        assert error is None and f.commands == [['unbind', '--guid', GUID]]
        results.append(dict(case='owned-guid-fallback-with-null-busid',
                            passed=True, error=error, commands=f.commands))

        f = fixture('late-retention')
        f.proof()
        def cross_deadline():
            if f.state_reads == 5:
                f.clock.t = 601.0
        f.state_hook = cross_deadline
        status = f.run()
        assert status['phase'] == 'restored' and f.clock.t > f.plan['ttl']
        assert any(c[0] == 'unbind' for c in f.commands) and f.capture_recoveries
        results.append(dict(case='late-state-result-refuses-retention-after-ttl',
                            passed=True, elapsed=f.clock.t, status=status,
                            commands=f.commands))

        f = fixture('post-stop-prebind-failure')
        def prebind_failure():
            if f.state_reads == 2:
                raise RuntimeError('mock state query failed after capture stopped')
        f.state_hook = prebind_failure
        status = f.run()
        assert status['phase'] == 'restored' and (f.session / 'stop').exists()
        assert not f.commands and f.capture_recoveries
        results.append(dict(case='prebind-failure-invokes-new-capture-recovery',
                            passed=True, status=status, commands=f.commands))

        f = fixture('post-bind-state-failure')
        def postbind_failure():
            if f.state_reads == 3:
                raise RuntimeError('mock transient post-bind state failure')
        f.state_hook = postbind_failure
        status = f.run()
        assert status['phase'] == 'restored' and f.item['PersistedGuid'] is None
        assert [c[0] for c in f.commands] == ['bind', 'attach', 'unbind']
        assert f.capture_recoveries
        results.append(dict(case='successful-bind-transient-state-error-retries-observation-only',
                            passed=True, status=status, commands=f.commands))

        f = fixture('unknown-owner-refusal')
        f.item.update(PersistedGuid=GUID, IsForced=True)
        try: f.module.restore(f.plan, f.folder, None)
        except RuntimeError as exc: error = str(exc)
        else: raise AssertionError('unproven ownership accepted')
        assert not f.commands and 'No proven ownership GUID' in error
        results.append(dict(case='unknown-guid-is-never-adopted', passed=True,
                            error=error, commands=f.commands))

        f = fixture('changed-owner-refusal')
        f.item.update(PersistedGuid='00000000-0000-0000-0000-000000000001', IsForced=True)
        try: f.module.restore(f.plan, f.folder, GUID)
        except RuntimeError as exc: error = str(exc)
        else: raise AssertionError('replacement ownership accepted')
        assert not f.commands and 'Owned USBIP GUID changed' in error
        results.append(dict(case='changed-guid-refuses-mutation', passed=True,
                            error=error, commands=f.commands))

    receipt = dict(schema='p1-usbipd-independent-review-v1',
                   source_sha256=hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
                   physical_usb_exercised=False, subprocesses_invoked=False,
                   cases=results)
    OUTPUT.write_text(json.dumps(receipt, indent=2)+'\n')
    print(json.dumps(receipt, indent=2))


if __name__ == '__main__': main()
