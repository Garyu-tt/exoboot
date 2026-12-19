#!/usr/bin/env python3
"""Bound one explicitly identified USB device to WSL, with timed restoration.

Windows-only physical diagnostic helper. Call prepare first and inspect plan.json;
start launches an independent Windows process. Only that process binds/unbinds.
Retention requires an operator receipt after real ACM and data-path acceptance.
"""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time
import uuid


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def put(path, value):
    temp = path.with_suffix(path.suffix + '.tmp')
    temp.write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')
    os.replace(temp, path)


def read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def command(plan, folder, *args):
    result = subprocess.run([plan['usbipd'], *args], capture_output=True,
                            text=True, encoding='utf-8', errors='replace', timeout=35)
    with (folder / 'commands.jsonl').open('a', encoding='utf-8') as stream:
        stream.write(json.dumps({'utc': now(), 'args': list(args),
                                'code': result.returncode, 'stdout': result.stdout,
                                'stderr': result.stderr}) + '\n')
    return result


def state(plan, folder):
    result = command(plan, folder, 'state')
    if result.returncode:
        raise RuntimeError('usbipd state failed')
    return json.loads(result.stdout)['Devices']


def observe_after_successful_bind(plan, folder):
    # Retry only a read after the acknowledged mutation, never the bind itself.
    # Keep null-owner refusal: a valid but mismatching state is not retried.
    for attempt in range(3):
        try:
            return state(plan, folder)
        except (RuntimeError, ValueError, OSError, subprocess.TimeoutExpired):
            if attempt == 2:
                raise
            time.sleep(0.5)


def target(plan, devices):
    found = [d for d in devices if d['InstanceId'] == plan['instance_id']]
    if len(found) != 1 or found[0]['BusId'] != plan['busid']:
        raise RuntimeError('Expected physical USB identity/bus changed')
    return found[0]


def others(plan, devices):
    keys = ('InstanceId', 'BusId', 'PersistedGuid', 'IsForced', 'ClientIPAddress')
    return sorted([{k: d.get(k) for k in keys} for d in devices
                   if d['InstanceId'] != plan['instance_id']], key=lambda d: d['InstanceId'])


def require_original(plan, devices):
    item = target(plan, devices)
    if item['PersistedGuid'] is not None or item['IsForced'] or item['ClientIPAddress']:
        raise RuntimeError('Device is already owned/shared; refusing')
    if others(plan, devices) != plan['other_devices']:
        raise RuntimeError('Other USB inventory changed; inspect before retry')


def restore(plan, folder, owned_guid):
    devices = state(plan, folder)
    matches = [d for d in devices if d['InstanceId'] == plan['instance_id']]
    if len(matches) != 1:
        raise RuntimeError('Physical identity missing/ambiguous during restoration')
    item = matches[0]
    if owned_guid is None and (item.get('PersistedGuid') or item['IsForced'] or item['ClientIPAddress']):
        raise RuntimeError('No proven ownership GUID; refuse to unbind another operation')
    if owned_guid is not None:
        if item.get('PersistedGuid') != owned_guid:
            raise RuntimeError('Owned USBIP GUID changed; refuse unbind')
        result = command(plan, folder, 'unbind', '--guid', owned_guid)
        if result.returncode:
            raise RuntimeError('Owned USBIP unbind failed')
    deadline = time.monotonic() + 25
    while True:
        devices = state(plan, folder)
        try:
            matches = [d for d in devices if d['InstanceId'] == plan['instance_id']]
            if len(matches) != 1:
                raise RuntimeError('Physical identity missing after restoration')
            item = matches[0]
            if item.get('PersistedGuid') or item['IsForced'] or item['ClientIPAddress']:
                raise RuntimeError('Device still shared after restoration')
            if others(plan, devices) != plan['other_devices']:
                raise RuntimeError('Other USB inventory changed; no mutation to others attempted')
            break
        except RuntimeError:
            if time.monotonic() >= deadline:
                raise
            time.sleep(0.5)
    put(folder / 'restored.json', {'utc': now(), 'devices': devices})


def restore_acm(plan, folder):
    script = Path(plan['capture_script'])
    if hashlib.sha256(script.read_bytes()).hexdigest() != plan['capture_sha256']:
        raise RuntimeError('ACM recovery script identity changed')
    recovery = script.parent / ('serial-' + plan['recovery_session'])
    recovery.mkdir()
    (recovery / 'commands').mkdir()
    with (recovery / 'driver.log').open('xb') as log:
        child = subprocess.Popen([sys.executable, '-B', str(script), '--capture', plan['recovery_session']],
                                 stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT,
                                 close_fds=True, creationflags=subprocess.DETACHED_PROCESS |
                                 subprocess.CREATE_NEW_PROCESS_GROUP | subprocess.CREATE_BREAKAWAY_FROM_JOB)
    put(recovery / 'launch.json', {'utc': now(), 'pid': child.pid, 'script_sha256': plan['capture_sha256']})
    deadline = time.monotonic() + 130
    queued = False
    marker = '__USBIP_ACM_RESTORED_' + plan['nonce'] + '__'
    while time.monotonic() < deadline:
        status_path = recovery / 'status.json'
        if status_path.exists():
            status = read(status_path)
            if status.get('phase') == 'connected' and status.get('updated_utc'):
                if status.get('serial_number') != plan['serial_number']:
                    raise RuntimeError('Recovered ACM physical identity mismatch')
                if not queued:
                    line = "printf '" + marker + "\\n'; /p0/busybox cat /proc/sys/kernel/random/boot_id\n"
                    command_file = recovery / 'commands' / '0001-usbip-restore-proof.txt'
                    pending_file = command_file.with_suffix('.pending')
                    with pending_file.open('xb') as stream:
                        stream.write(line.encode('ascii'))
                    os.rename(pending_file, command_file)
                    queued = True
                raw = (recovery / 'received.bin').read_bytes().replace(b'\r', b'')
                expected = ('\n' + marker + '\n' + plan['host_boot_id'] + '\n').encode('ascii')
                if expected in raw:
                    put(folder / 'acm-restored.json', {'utc': now(), 'session': str(recovery),
                        'pid': child.pid, 'port': status['port'], 'boot_id': plan['host_boot_id'],
                        'rx_sha256': hashlib.sha256((recovery / 'received.bin').read_bytes()).hexdigest()})
                    return
            elif status.get('phase') in ('disconnected-or-error', 'no-device-within-120s', 'stopped'):
                raise RuntimeError('ACM restoration capture failed: ' + str(status))
        time.sleep(0.25)
    raise RuntimeError('ACM restoration live challenge deadline expired')


def run(folder):
    plan = read(folder / 'plan.json')
    owned_guid = None
    mutation_attempted = False
    serial_stopped = False
    retained = False
    outcome = {'phase': 'armed', 'utc': now(), 'pid': os.getpid(),
               'nonce': plan['nonce'], 'deadline_seconds': plan['ttl']}
    deadline = time.monotonic() + plan['ttl']
    try:
        with (folder / 'single-use').open('x') as stream:
            stream.write(now())
        require_original(plan, state(plan, folder))
        session = Path(plan['serial_session'])
        status = read(session / 'status.json')
        age = (datetime.datetime.now(datetime.timezone.utc) -
               datetime.datetime.fromisoformat(status['updated_utc'])).total_seconds()
        if status['phase'] != 'connected' or status['port'] != 'COM3' or not 0 <= age < 15:
            raise RuntimeError('Original ACM owner is not live')
        if any(not p.with_suffix('.sent.json').exists() for p in (session / 'commands').glob('*.txt')):
            raise RuntimeError('Pending serial command; refusing handoff')
        put(folder / 'status.json', outcome)
        (session / 'stop').touch(exist_ok=False)
        stop_deadline = time.monotonic() + 10
        while read(session / 'status.json')['phase'] != 'stopped':
            if time.monotonic() >= stop_deadline:
                raise RuntimeError('ACM owner did not close')
            time.sleep(0.1)
        serial_stopped = True
        require_original(plan, state(plan, folder))
        mutation_attempted = True
        bound = command(plan, folder, 'bind', '--busid', plan['busid'], '--force')
        current = observe_after_successful_bind(plan, folder) if bound.returncode == 0 else state(plan, folder)
        item = target(plan, current)
        if bound.returncode == 0 and item['IsForced']:
            owned_guid = item.get('PersistedGuid')
        put(folder / 'bound.json', {'utc': now(), 'devices': current, 'owned_guid': owned_guid})
        if bound.returncode or not owned_guid or not item['IsForced']:
            raise RuntimeError('Scoped USBIP binding failed')
        if others(plan, current) != plan['other_devices']:
            raise RuntimeError('Other USB inventory changed after bind')
        attached = command(plan, folder, 'attach', '--wsl', plan['distribution'], '--busid', plan['busid'])
        current = state(plan, folder)
        item = target(plan, current)
        if attached.returncode or item.get('PersistedGuid') != owned_guid or not item['ClientIPAddress']:
            raise RuntimeError('Scoped WSL attachment failed')
        if others(plan, current) != plan['other_devices']:
            raise RuntimeError('Other USB inventory changed after attach')
        outcome.update(phase='waiting-for-proof', utc=now(), owned_guid=owned_guid)
        put(folder / 'status.json', outcome)
        put(folder / 'attached.json', {'utc': now(), 'devices': current})
        while time.monotonic() < deadline:
            confirmation = folder / 'retain.json'
            if confirmation.exists():
                proof = read(confirmation)
                if proof.get('nonce') != plan['nonce'] or not re.fullmatch('[a-f0-9]{64}', proof.get('proof_sha256', '')):
                    raise RuntimeError('Invalid retention receipt')
                proof_file = folder / 'acceptance.json'
                if hashlib.sha256(proof_file.read_bytes()).hexdigest() != proof['proof_sha256']:
                    raise RuntimeError('Acceptance receipt digest mismatch')
                accepted = read(proof_file)
                if accepted.get('instance_id') != plan['instance_id'] or accepted.get('nonce') != plan['nonce']:
                    raise RuntimeError('Acceptance receipt physical identity mismatch')
                if accepted.get('acm_verified') is not True or accepted.get('data_verified') is not True:
                    raise RuntimeError('ACM and data path must both be accepted')
                current = state(plan, folder)
                item = target(plan, current)
                if item.get('PersistedGuid') != owned_guid or not item['ClientIPAddress']:
                    raise RuntimeError('USBIP owner changed before retention')
                if others(plan, current) != plan['other_devices']:
                    raise RuntimeError('Other USB inventory changed before retention')
                if time.monotonic() >= deadline:
                    raise RuntimeError('Acceptance arrived after monotonic deadline')
                retained = True
                outcome.update(phase='retained', utc=now(), proof_sha256=proof['proof_sha256'])
                break
            time.sleep(0.5)
        if not retained:
            outcome.update(phase='deadline-expired', utc=now())
    except Exception as error:
        outcome.update(phase='failed', utc=now(), error=str(error))
    finally:
        if not retained and (mutation_attempted or serial_stopped):
            try:
                if mutation_attempted:
                    restore(plan, folder, owned_guid)
                if serial_stopped:
                    restore_acm(plan, folder)
                outcome.update(phase='restored', utc=now())
            except Exception as error:
                outcome.update(phase='restore-failed', restore_error=str(error), utc=now())
        put(folder / 'status.json', outcome)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('prepare', 'start', 'run'))
    parser.add_argument('folder', type=Path)
    parser.add_argument('--usbipd', default=r'C:\Program Files\usbipd-win\usbipd.exe')
    parser.add_argument('--instance-id')
    parser.add_argument('--busid')
    parser.add_argument('--serial-session', type=Path)
    parser.add_argument('--capture-script', type=Path)
    parser.add_argument('--serial-number')
    parser.add_argument('--host-boot-id')
    parser.add_argument('--recovery-session', default='08-ncm-usbip-restore')
    parser.add_argument('--distribution', default='Ubuntu')
    parser.add_argument('--ttl', type=int, default=600)
    args = parser.parse_args()
    if os.name != 'nt':
        parser.error('Windows supervisor required')
    folder = args.folder.resolve()
    if args.action == 'prepare':
        if not args.instance_id or not args.busid or args.serial_session is None or not 60 <= args.ttl <= 600:
            parser.error('Explicit identity, bus, serial owner and TTL60..600 required')
        if args.capture_script is None or not args.serial_number or not re.fullmatch('[a-f0-9-]{36}', args.host_boot_id or ''):
            parser.error('Explicit recovery capture script, serial and original host boot required')
        if not re.fullmatch('[0-9]{2}-[a-z0-9-]+', args.recovery_session):
            parser.error('Fresh named recovery capture required')
        recovery_script = args.capture_script.resolve()
        if (recovery_script.parent / ('serial-' + args.recovery_session)).exists():
            raise RuntimeError('Recovery session already exists')
        folder.mkdir()
        plan = dict(usbipd=args.usbipd, instance_id=args.instance_id, busid=args.busid,
                    serial_session=str(args.serial_session.resolve()), distribution=args.distribution,
                    capture_script=str(recovery_script), capture_sha256=hashlib.sha256(recovery_script.read_bytes()).hexdigest(),
                    serial_number=args.serial_number, host_boot_id=args.host_boot_id, recovery_session=args.recovery_session,
                    ttl=args.ttl, nonce=uuid.uuid4().hex, prepared_utc=now())
        devices = state(plan, folder)
        plan['other_devices'] = others(plan, devices)
        require_original(plan, devices)
        put(folder / 'before.json', devices)
        put(folder / 'plan.json', plan)
        print(json.dumps(plan))
    elif args.action == 'start':
        if (folder / 'supervisor.json').exists() or (folder / 'single-use').exists():
            raise RuntimeError('Attempt already started')
        with (folder / 'driver.log').open('xb') as log:
            child = subprocess.Popen([sys.executable, '-B', str(Path(__file__).resolve()), 'run', str(folder)],
                                     stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT,
                                     close_fds=True, creationflags=subprocess.DETACHED_PROCESS |
                                     subprocess.CREATE_NEW_PROCESS_GROUP | subprocess.CREATE_BREAKAWAY_FROM_JOB)
        put(folder / 'supervisor.json', {'pid': child.pid, 'started_utc': now()})
        print(json.dumps({'pid': child.pid}))
    else:
        run(folder)


if __name__ == '__main__':
    main()
