#!/usr/bin/env python3
"""Capture the one P0 ACM device and send explicitly queued local commands once."""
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

BASE = Path(__file__).resolve().parent


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def state(path, value):
    temp = path.with_suffix('.tmp')
    temp.write_text(json.dumps(value, indent=2)+'\n', encoding='utf-8')
    os.replace(temp, path)


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--start')
    p.add_argument('--capture')
    a = p.parse_args()
    name = a.start or a.capture
    if not name or not re.fullmatch(r'[0-9]{2}-[a-z0-9-]+', name):
        raise ValueError('Unique named session required')
    folder = BASE/('serial-'+name)
    if a.start:
        folder.mkdir(exist_ok=False)
        (folder/'commands').mkdir()
        with (folder/'driver.log').open('xb') as log:
            child = subprocess.Popen([sys.executable, '-B', __file__, '--capture', name],
                                     stdout=log, stderr=subprocess.STDOUT,
                                     stdin=subprocess.DEVNULL, close_fds=True,
                                     **({'creationflags': subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP | subprocess.CREATE_BREAKAWAY_FROM_JOB} if os.name == 'nt' else {'start_new_session': True}))
        launch = {'utc': now(), 'pid': child.pid, 'session': str(folder),
                  'script_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest()}
        (folder/'launch.json').write_text(json.dumps(launch, indent=2), encoding='utf-8')
        print(json.dumps(launch))
        return
    import serial
    import serial.tools.list_ports
    status = {'started_utc': now(), 'phase': 'waiting-for-0955-7020', 'received_bytes': 0,
              'sent_bytes': 0, 'commands_sent': [], 'purpose': 'physical ARM host USB console'}
    state(folder/'status.json', status)
    port = None
    deadline = time.monotonic()+120
    try:
        while time.monotonic() < deadline:
            found = [x for x in serial.tools.list_ports.comports()
                     if x.vid == 0x0955 and x.pid == 0x7020 and x.serial_number == 'NXV-2889FE3E-2FFA0E']
            if len(found) > 1:
                raise RuntimeError('Ambiguous P0 ACM devices; none opened')
            if found:
                port = found[0]
                break
            if (folder/'stop').exists():
                status['phase'] = 'stopped-before-connect'
                return
            time.sleep(0.5)
        if port is None:
            status['phase'] = 'no-device-within-120s'
            return
        status.update(phase='connected', connected_utc=now(), port=port.device,
                      vid=port.vid, pid=port.pid, serial_number=port.serial_number,
                      location=port.location, description=port.description)
        state(folder/'status.json', status)
        with serial.Serial(port.device, 115200, timeout=0.1, write_timeout=3,
                           xonxoff=False, rtscts=False, dsrdtr=False,
                           **({'exclusive': True} if os.name != 'nt' else {})) as line:
            if os.name != 'nt':
                import fcntl, termios
                fcntl.ioctl(line.fileno(), termios.TIOCEXCL)
            line.dtr = True
            with (folder/'received.bin').open('xb') as rx, (folder/'transmitted.bin').open('xb') as tx:
                last_status = time.monotonic()
                while not (folder/'stop').exists():
                    b = line.read(min(max(line.in_waiting, 1), 65536))
                    if b:
                        rx.write(b); rx.flush()
                        status['received_bytes'] += len(b)
                    if status['received_bytes'] > 64*1024*1024:
                        raise RuntimeError('Capture reached bounded 64 MiB limit')
                    for command in sorted((folder/'commands').glob('*.txt')):
                        if not re.fullmatch(r'[0-9]{4}-[a-z0-9-]+\.txt', command.name):
                            raise ValueError('Unexpected command filename')
                        receipt = command.with_suffix('.sent.json')
                        if receipt.exists():
                            continue
                        content = command.read_bytes()
                        if not 0 < len(content) <= 800 or b'\0' in content or not content.endswith(b'\n'):
                            raise ValueError('Invalid command size/termination')
                        record = {'utc': now(), 'sha256': hashlib.sha256(content).hexdigest(),
                                  'bytes': len(content), 'outcome': 'intent'}
                        with receipt.open('x') as out:
                            json.dump(record, out, indent=2)
                        count = line.write(content)
                        line.flush()
                        tx.write(content[:count]); tx.flush()
                        if count != len(content):
                            raise RuntimeError('Partial serial write; do not replay automatically')
                        status['sent_bytes'] += count
                        status['commands_sent'].append(command.name)
                        record.update(outcome='sent-once', completed_utc=now())
                        state(receipt, record)
                    if time.monotonic()-last_status >= 2:
                        status['updated_utc'] = now()
                        state(folder/'status.json', status)
                        last_status = time.monotonic()
        status['phase'] = 'stopped'
    except Exception as error:
        status.update(phase='disconnected-or-error', error=repr(error))
        raise
    finally:
        status['ended_utc'] = now()
        state(folder/'status.json', status)


if __name__ == '__main__':
    main()
