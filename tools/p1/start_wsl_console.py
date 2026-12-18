#!/usr/bin/env python3
"""Keep the selected distro live, or start the sole WSL console in a detached Windows client."""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('action', choices=('keepalive', 'capture'))
p.add_argument('name')
p.add_argument('--attempt')
p.add_argument('--seconds', type=int, default=900)
a = p.parse_args()
if os.name != 'nt' or not re.fullmatch('[0-9]{2}-[a-z0-9-]+', a.name):
    p.error('Windows and a fresh named operation are required')
base = Path(__file__).resolve().parent
if a.action == 'keepalive':
    if not 60 <= a.seconds <= 1800:
        p.error('Bounded keepalive60..1800 seconds required')
    folder = base / ('wsl-keepalive-' + a.name)
    command = ['wsl.exe', '-d', 'Ubuntu', '--', 'sleep', str(a.seconds)]
else:
    if not a.attempt or not re.fullmatch('[a-z0-9-]+', a.attempt):
        p.error('Explicit pending USBIP attempt required')
    attempt = base / a.attempt
    status = json.loads((attempt / 'status.json').read_text())
    plan = json.loads((attempt / 'plan.json').read_text())
    if status['phase'] != 'waiting-for-proof' or status['nonce'] != plan['nonce']:
        raise RuntimeError('No current USBIP handoff to accept')
    script = Path(plan['capture_script'])
    if hashlib.sha256(script.read_bytes()).hexdigest() != plan['capture_sha256']:
        raise RuntimeError('Reviewed capture script changed')
    if script.parent != base or script.drive != 'C:':
        raise RuntimeError('Unexpected capture path')
    wsl_script = '/mnt/c/' + '/'.join(script.parts[1:])
    folder = base / ('serial-' + a.name)
    command = ['wsl.exe', '-d', plan['distribution'], '-u', 'root', '--',
               'python3', '-B', wsl_script, '--capture', a.name]
folder.mkdir()
if a.action == 'capture':
    (folder / 'commands').mkdir()
with (folder / 'driver.log').open('xb') as log:
    child = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=log,
                             stderr=subprocess.STDOUT, close_fds=True,
                             creationflags=subprocess.DETACHED_PROCESS |
                             subprocess.CREATE_NEW_PROCESS_GROUP | subprocess.CREATE_BREAKAWAY_FROM_JOB)
receipt = {'utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
           'pid': child.pid, 'argv': command, 'action': a.action,
           'script_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest()}
(folder / 'launch.json').write_text(json.dumps(receipt, indent=2) + '\n')
print(json.dumps(receipt))
