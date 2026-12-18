#!/usr/bin/env python3
"""Verify already exported physical evidence. No hardware/network/process API."""
import hashlib
import json
from pathlib import Path

BASE = Path(__file__).resolve().parent.parent
INSTANCE = r'USB\VID_0955&PID_7020\NXV-2889FE3E-2FFA0E'
BOOT = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'
NETWORK_SHA = 'c55751e20d4328b0555efb19f3640ebf3e27c4fc0f64cf03d2dfdae00d4a87ab'


def read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def identity(devices):
    keys = ['InstanceId', 'BusId', 'PersistedGuid', 'IsForced', 'ClientIPAddress']
    return sorted([{k: row.get(k) for k in keys} for row in devices], key=lambda x: x['InstanceId'])


def target(devices):
    found = [row for row in devices if row['InstanceId'] == INSTANCE]
    assert len(found) == 1
    return found[0]


def main():
    old = BASE / 'usbipd-attempts-01-02'
    retained = BASE / 'usbipd-attempt-03'
    hashes = []
    for folder in [old, retained]:
        for manifest in sorted(folder.glob('*hashes.json')):
            data = read(manifest)
            for record in data.get('files', [data] if 'path' in data else []):
                path = (folder / record['content_reference']) if 'content_reference' in record else folder / 'raw' / record['path']
                assert path.stat().st_size == record['bytes'], str(path)
                assert digest(path) == record['sha256'], str(path)
                hashes.append(dict(path=str(path.relative_to(BASE)), bytes=record['bytes'], sha256=record['sha256']))
    cases = []
    for number, capture in [('01', '08'), ('02', '09')]:
        folder = old / 'raw' / ('p1-ncm-wsl-proshka-' + number)
        plan = read(folder / 'plan.json')
        status = read(folder / 'status.json')
        bound = read(folder / 'bound.json')
        restored = read(folder / 'restored.json')
        acm = read(folder / 'acm-restored.json')
        before = read(folder / 'before.json')
        commands = [json.loads(line) for line in (folder / 'commands.jsonl').read_text(encoding='utf-8-sig').splitlines()]
        mutations = [row for row in commands if row['args'] != ['state']]
        assert [x['args'][0] for x in mutations] == ['bind', 'attach', 'unbind']
        assert mutations[0]['code'] == 0 and mutations[-1]['code'] == 0
        assert mutations[-1]['args'] == ['unbind', '--guid', bound['owned_guid']]
        assert status['phase'] == 'restored' and status['nonce'] == plan['nonce']
        assert identity(before) == identity(restored['devices'])
        assert identity([x for x in before if x['InstanceId'] != INSTANCE]) == plan['other_devices']
        assert identity([x for x in bound['devices'] if x['InstanceId'] != INSTANCE]) == plan['other_devices']
        assert not target(before)['IsForced'] and target(before)['PersistedGuid'] is None
        assert not target(restored['devices'])['IsForced'] and target(restored['devices'])['PersistedGuid'] is None
        assert acm['boot_id'] == BOOT and acm['port'] == 'COM3'
        capture_folder = old / 'raw' / ('serial-' + capture + '-ncm-usbip-restore')
        raw = (capture_folder / 'received.bin').read_bytes()
        assert hashlib.sha256(raw).hexdigest() == acm['rx_sha256']
        marker = ('\n__USBIP_ACM_RESTORED_' + plan['nonce'] + '__\n' + BOOT + '\n').encode()
        assert marker in raw.replace(b'\r', b'')
        if number == '01':
            assert mutations[1]['code'] == 1
            assert 'selected WSL distribution is not running' in mutations[1]['stderr']
            assert not (folder / 'retain.json').exists()
        else:
            assert mutations[1]['code'] == 0
            assert (folder / 'acceptance.json').stat().st_size == 0
            assert 'Expecting value' in status['error']
            assert read(folder / 'retain.json')['proof_sha256'] == digest(folder / 'acceptance.json')
            assert digest(folder / 'network-proof.tgz') == NETWORK_SHA
            assert (folder / 'network-proof.tgz').stat().st_size == 59283
        cases.append(dict(attempt=number, nonce=plan['nonce'], owned_guid=bound['owned_guid'],
                          final_phase=status['phase'], stop_reason=status['error'],
                          scoped_unbind_code=mutations[-1]['code'],
                          original_and_other_usb_identities_restored=True,
                          actual_acm_marker_and_boot_verified=True, restored_pid=acm['pid'],
                          final_utc=status['utc']))

    folder = retained / 'raw'
    plan = read(folder / 'plan.json')
    status = read(folder / 'status.json')
    accepted = read(folder / 'acceptance.json')
    retain = read(folder / 'retain.json')
    bound = read(folder / 'bound.json')
    attached = read(folder / 'attached.json')
    commands = [json.loads(line) for line in (folder / 'commands.jsonl').read_text(encoding='utf-8-sig').splitlines()]
    mutations = [row for row in commands if row['args'] != ['state']]
    assert [row['args'][0] for row in mutations] == ['bind', 'attach']
    assert all(row['code'] == 0 for row in mutations)
    assert status['phase'] == 'retained'
    assert status['nonce'] == plan['nonce'] == accepted['nonce'] == retain['nonce']
    assert digest(folder / 'acceptance.json') == status['proof_sha256'] == retain['proof_sha256']
    assert accepted['instance_id'] == plan['instance_id'] == INSTANCE
    assert accepted['host_boot_id'] == plan['host_boot_id'] == BOOT
    assert accepted['acm_verified'] is True and accepted['data_verified'] is True
    assert accepted['serial_port'] == '/dev/ttyACM0'
    assert accepted['transfer_bytes'] == 59283 and accepted['transfer_sha256'] == NETWORK_SHA
    assert digest(folder / 'serial-proof.bin') == accepted['serial_sha256']
    serial = (folder / 'serial-proof.bin').read_bytes().replace(b'\r', b'')
    marker = ('\n__WSL_NCM_SERIAL_PROOF_' + plan['nonce'] + '__\n' + BOOT + '\n').encode()
    assert marker in serial
    assert b'3 packets transmitted, 3 packets received, 0% packet loss' in serial
    assert status['owned_guid'] == bound['owned_guid'] == target(attached['devices'])['PersistedGuid']
    assert target(attached['devices'])['ClientIPAddress']
    last_devices = json.loads([row for row in commands if row['args'] == ['state']][-1]['stdout'])['Devices']
    assert target(last_devices)['PersistedGuid'] == status['owned_guid']
    assert target(last_devices)['ClientIPAddress']
    for devices in [bound['devices'], attached['devices'], last_devices]:
        assert identity([row for row in devices if row['InstanceId'] != INSTANCE]) == plan['other_devices']
    cases.append(dict(attempt='03', nonce=plan['nonce'], owned_guid=status['owned_guid'],
                      final_phase=status['phase'], final_utc=status['utc'],
                      acceptance_sha256=digest(folder / 'acceptance.json'),
                      actual_acm_marker_and_boot_verified=True,
                      actual_switch_to_wsl_ping='3/3 replies, 0% loss',
                      network_file_bytes=59283, network_file_sha256=NETWORK_SHA,
                      unchanged_other_usb_identities=True,
                      wsl_to_switch_ping_scope='3/3 replies reported by the root operator; terminal stdout is not in this immutable guard packet'))
    result = dict(scope='Independent checks of stored physical evidence, not a new hardware trial',
                  hardware_invocations=0, artifact_hashes_verified=len(hashes),
                  artifacts=hashes, attempts=cases,
                  accepted_scope='Guarded host USB transport and recovered sole ACM ownership. No S31 launch, guest network, KDE or rendering claim.')
    (Path(__file__).parent / 'physical-transport-verification.json').write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps({key:result[key] for key in ['artifact_hashes_verified', 'attempts', 'hardware_invocations']}))


if __name__ == '__main__':
    main()
