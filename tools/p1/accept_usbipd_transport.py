#!/usr/bin/env python3
"""Publish a retention receipt only after exact live serial and network bytes."""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import re


def load(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def publish(path, raw):
    temporary = path.with_suffix(path.suffix + '.pending')
    with temporary.open('xb') as stream:
        stream.write(raw)
        stream.flush()
        os.fsync(stream.fileno())
    # A complete immutable file becomes visible without clobbering another receipt.
    os.link(temporary, path)
    temporary.unlink()


def accept(folder, session, expected_bytes, expected_sha):
    plan = load(folder / 'plan.json')
    guard = load(folder / 'status.json')
    state = load(session / 'status.json')
    if guard['phase'] != 'waiting-for-proof' or guard['nonce'] != plan['nonce']:
        raise ValueError('USBIP guard is not waiting for this proof')
    age = (datetime.datetime.now(datetime.timezone.utc) -
           datetime.datetime.fromisoformat(state['updated_utc'])).total_seconds()
    if (state['phase'] != 'connected' or state['serial_number'] != plan['serial_number']
            or not state['port'].startswith('/dev/ttyACM') or not 0 <= age < 15):
        raise ValueError('Expected live WSL ACM owner not present')
    raw = (session / 'received.bin').read_bytes()
    marker = ('\n__WSL_NCM_SERIAL_PROOF_' + plan['nonce'] + '__\n' + plan['host_boot_id'] + '\n').encode('ascii')
    if marker not in raw.replace(b'\r', b''):
        raise ValueError('Missing actual serial challenge and original boot ID')
    network = (folder / 'network-proof.tgz').read_bytes()
    if len(network) != expected_bytes or hashlib.sha256(network).hexdigest() != expected_sha:
        raise ValueError('Network byte count or expected digest differs')
    if any((folder / name).exists() for name in ('serial-proof.bin', 'acceptance.json', 'retain.json')):
        raise ValueError('Acceptance files already exist; do not reuse attempt')
    receipt = {'utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
               'instance_id': plan['instance_id'], 'nonce': plan['nonce'],
               'host_boot_id': plan['host_boot_id'], 'acm_verified': True,
               'data_verified': True, 'serial_port': state['port'], 'capture': str(session),
               'transport': 'standard Linux cdc_ncm via WSL USBIP',
               'transfer_bytes': len(network), 'transfer_sha256': expected_sha,
               'serial_sha256': hashlib.sha256(raw).hexdigest()}
    encoded = (json.dumps(receipt, indent=2) + '\n').encode('utf-8')
    publish(folder / 'serial-proof.bin', raw)
    publish(folder / 'acceptance.json', encoded)
    digest = hashlib.sha256(encoded).hexdigest()
    publish(folder / 'retain.json', (json.dumps({'nonce': plan['nonce'], 'proof_sha256': digest}) + '\n').encode())
    return {'receipt': receipt, 'acceptance_sha256': digest}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    parser.add_argument('session', type=Path)
    parser.add_argument('--bytes', type=int, required=True)
    parser.add_argument('--sha256', required=True)
    args = parser.parse_args()
    if args.bytes <= 0 or not re.fullmatch('[a-f0-9]{64}', args.sha256):
        parser.error('Explicit positive byte count and expected SHA256 required')
    print(json.dumps(accept(args.folder, args.session, args.bytes, args.sha256)))
