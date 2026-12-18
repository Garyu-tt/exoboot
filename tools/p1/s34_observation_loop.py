#!/usr/bin/env python3
"""Detached WSL observations only; never controls the guest or its processes."""
import argparse, datetime as dt, hashlib, json, os, subprocess, sys, time, uuid
from pathlib import Path

OBSERVER_SHA = '29a984aa6eb2d468c1f0662710ca9fe53e0eed07e6b8180e201288902ee88262'
INTERVAL, MAX_CALLS, WALL, CHILD_TIMEOUT = 60, 120, 7200, 65
def utc():
    return dt.datetime.now(dt.timezone.utc).isoformat()

def save(path, data):
    with path.open('xb') as stream:
        stream.write(data)
        stream.flush()
        os.fsync(stream.fileno())

def status(path, value):
    temporary = path.with_name(path.name + '.' + uuid.uuid4().hex + '.tmp')
    save(temporary, (json.dumps(value, indent=2) + '\n').encode())
    os.replace(temporary, path)

def pinned(path):
    if not path.is_file() or path.stat().st_size > 65536:
        raise ValueError('observer is not a bounded regular file')
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != OBSERVER_SHA:
        raise ValueError('observer SHA256 mismatch')
    return data

def run(output, observer):
    began = time.monotonic()
    deadline, next_start = began + WALL, began
    launch = json.loads((output / 'launch.json').read_text())
    if observer != output / 'observer.py' or launch['observer_sha256'] != OBSERVER_SHA:
        raise ValueError('owned observer contract mismatch')
    save(output / 'run-once', (str(os.getpid()) + '\n').encode())
    owner = {'pid': os.getpid(), 'pgid': os.getpgrp(), 'started_utc': utc(),
             'starttime': Path('/proc/self/stat').read_text().rsplit(') ', 1)[1].split()[19],
             'boot_id': Path('/proc/sys/kernel/random/boot_id').read_text().strip()}
    status(output / 'owner.json', owner)
    latest = {'state': 'starting', 'observations': 0, 'owner': owner}
    status(output / 'latest.json', latest)
    for number in range(1, MAX_CALLS + 1):
        time.sleep(min(max(0, next_start - time.monotonic()), max(0, deadline - time.monotonic())))
        if time.monotonic() >= deadline:
            break
        next_start = time.monotonic() + INTERVAL
        stdout, stderr = output / f'{number:03}.stdout', output / f'{number:03}.stderr'
        latest = {'state': 'running', 'observations': number, 'started_utc': utc(),
                  'stdout': str(stdout), 'stderr': str(stderr), 'owner': owner}
        try:
            pinned(observer)
            command = [sys.executable, '-I', '-B', str(observer), '--output-root', str(output / 'observations')]
            with stdout.open('xb') as out, stderr.open('xb') as err:
                try:
                    result = subprocess.run(command, stdin=subprocess.DEVNULL, stdout=out, stderr=err,
                                            timeout=min(CHILD_TIMEOUT, max(0, deadline - time.monotonic())))
                finally:
                    for stream in (out, err):
                        stream.flush()
                        os.fsync(stream.fileno())
            latest['returncode'] = result.returncode
            if result.returncode:
                raise RuntimeError(f'observer exited {result.returncode}')
            if stdout.stat().st_size > 65536:
                raise ValueError('observer JSON exceeds bound')
            observed = json.loads(stdout.read_text())
            if not isinstance(observed, dict) or observed.get('validated') is not True:
                raise ValueError('observer result is not validated')
            raw = observed['terminal_records']['raw_status']
            if raw is not None and (type(raw) is not int or not 0 <= raw <= 255):
                raise ValueError('invalid raw-status')
            latest['observation'] = observed
            if raw is not None:
                latest.update(state='terminal', reason='raw-status')
        except Exception as error:
            latest.update(state='error', error=type(error).__name__ + ': ' + str(error)[:1000])
        latest.update(finished_utc=utc(), elapsed_seconds=time.monotonic() - began)
        status(output / 'latest.json', latest)
        if latest['state'] != 'running':
            return 2 if latest['state'] == 'error' else 0
    latest.update(state='stopped', stopped_utc=utc(), elapsed_seconds=time.monotonic() - began,
                  reason='wall-limit' if time.monotonic() >= deadline else 'observation-limit')
    status(output / 'latest.json', latest)
    return 0
def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=('start', '_run'))
    parser.add_argument('--observer', type=Path, required=True)
    parser.add_argument('--output-root', type=Path, required=True)
    args = parser.parse_args()
    if 'microsoft' not in Path('/proc/sys/kernel/osrelease').read_text().lower():
        parser.error('this detached helper requires WSL')
    os.umask(0o077)
    output, observer = args.output_root.absolute(), args.observer.resolve(strict=True)
    if output != output.resolve():
        parser.error('output root must be canonical')
    if args.mode == '_run':
        return run(output, observer)
    data = pinned(observer)
    output.mkdir(mode=0o700, exist_ok=False)
    launcher = Path(__file__).resolve().read_bytes()
    save(output / 'observer.py', data)
    save(output / 'loop.py', launcher)
    status(output / 'launch.json', {'schema': 's34-observation-loop-v1', 'created_utc': utc(),
        'observer_source': str(observer), 'observer_sha256': OBSERVER_SHA,
        'launcher_sha256': hashlib.sha256(launcher).hexdigest(), 'interval_seconds': INTERVAL,
        'max_observations': MAX_CALLS, 'wall_seconds': WALL, 'child_timeout_seconds': CHILD_TIMEOUT})
    command = [sys.executable, '-I', '-B', str(output / 'loop.py'), '_run',
               '--observer', str(output / 'observer.py'), '--output-root', str(output)]
    with (output / 'loop.stdout').open('xb') as out, (output / 'loop.stderr').open('xb') as err:
        child = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=out, stderr=err,
                                 start_new_session=True, close_fds=True)
    receipt = {'pid': child.pid, 'output_root': str(output), 'command': command, 'created_utc': utc()}
    status(output / 'spawn.json', receipt)
    print(json.dumps(receipt))
    return 0

if __name__ == '__main__':
    raise SystemExit(main())
