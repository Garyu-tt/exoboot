#!/usr/bin/env python3
"""Exercise restoration proof parsing with fake Popen; never open serial/USB."""
import hashlib
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
from review_controls import Clock, load

SERIAL = 'NXV-2889FE3E-2FFA0E'
BOOT = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'
CAPTURE = Path(__file__).with_name('serial_capture_final.py')


def main():
    results = []
    with tempfile.TemporaryDirectory(prefix='usbipd-capture-no-device.') as raw:
        for case in ['real-shaped-response', 'echo-only', 'wrong-boot', 'wrong-serial', 'changed-script']:
            module = load(); module.time = Clock()
            root = Path(raw) / case; root.mkdir()
            folder = root / 'attempt'; folder.mkdir()
            script = root / 'capture.py'; script.write_bytes(CAPTURE.read_bytes())
            plan = dict(capture_script=str(script), capture_sha256=hashlib.sha256(script.read_bytes()).hexdigest(),
                        recovery_session='08-unit-recovery', nonce='b'*32,
                        serial_number=SERIAL, host_boot_id=BOOT)
            spawned = []
            def popen(argv, **kwargs):
                spawned.append(argv)
                recovery = script.parent / ('serial-' + plan['recovery_session'])
                status = dict(phase='connected', updated_utc=module.now(),
                              serial_number=SERIAL if case != 'wrong-serial' else 'UNOWNED', port='COM3')
                module.put(recovery / 'status.json', status)
                marker = '__USBIP_ACM_RESTORED_' + plan['nonce'] + '__'
                if case == 'echo-only':
                    received = "HOST# printf '" + marker + "\\n'; /p0/busybox cat /proc/sys/kernel/random/boot_id\n"
                else:
                    received = '\n' + marker + '\n' + (BOOT if case != 'wrong-boot' else '0'*36) + '\n'
                (recovery / 'received.bin').write_bytes(received.encode('ascii'))
                return SimpleNamespace(pid=1234)
            module.subprocess = SimpleNamespace(Popen=popen, DEVNULL=-3, STDOUT=-2,
                DETACHED_PROCESS=1, CREATE_NEW_PROCESS_GROUP=2, CREATE_BREAKAWAY_FROM_JOB=4)
            if case == 'changed-script': script.write_bytes(script.read_bytes()+b'\n')
            try:
                module.restore_acm(plan, folder)
                error = None
            except RuntimeError as exc:
                error = str(exc)
            succeeded = (folder / 'acm-restored.json').exists()
            if case == 'real-shaped-response':
                assert error is None and succeeded and len(spawned) == 1
                proof = module.read(folder / 'acm-restored.json')
                assert proof['boot_id'] == BOOT and proof['port'] == 'COM3'
            else:
                assert error is not None and not succeeded
                assert len(spawned) == (0 if case == 'changed-script' else 1)
            results.append(dict(case=case, passed=True, accepted=succeeded,
                                error=error, fake_spawns=len(spawned), virtual_elapsed=module.time.t))
    receipt = dict(schema='p1-usbipd-capture-proof-controls-v1',
                   helper_sha256=hashlib.sha256(Path(__file__).with_name('guarded_usbipd_final.py').read_bytes()).hexdigest(),
                   capture_sha256=hashlib.sha256(CAPTURE.read_bytes()).hexdigest(),
                   subprocesses_invoked=False, serial_or_usb_opened=False, cases=results)
    Path(__file__).with_name('capture-proof-result.json').write_text(json.dumps(receipt,indent=2)+'\n')
    print(json.dumps(receipt,indent=2))


if __name__ == '__main__': main()
