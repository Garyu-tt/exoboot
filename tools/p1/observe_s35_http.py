#!/usr/bin/env python3
"""Pinned S35 HTTP observations, reusing the S34 reader and bounded WSL loop."""
import argparse
import datetime as dt
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import types

BASE_URL = 'http://172.31.0.2:26388'
BOOT = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'
READER = 'observe_s34_http.py'
LOOP = 's34_observation_loop.py'
MODULES = {
    READER: '3b650637d067dd8368decd64138cc674b8adfdf6eff653cb0a4d0cca5424d6b6',
    LOOP: '56c915c3a0e80d0025f5b5dd1ef992c18d548a4eb29dba190b730d78049a3c28',
}
INTERVAL, MAX_CALLS, WALL = 60, 240, 14400


def digest(data):
    return hashlib.sha256(data).hexdigest()


def bounded(path, limit=65536):
    path = Path(path)
    if path.is_symlink() or not path.is_file() or path.stat().st_size > limit:
        raise ValueError('expected bounded regular file: ' + str(path))
    data = path.read_bytes()
    if len(data) > limit:
        raise ValueError('file grew beyond bound')
    return data


def unique_pairs(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError('duplicate configuration key')
        result[key] = value
    return result


def configuration(path):
    raw = bounded(path, 4096)
    value = json.loads(raw, object_pairs_hook=unique_pairs)
    keys = {'schema', 'runner_pid', 'runner_starttime', 'start_utc', 'host_boot_id'}
    if not isinstance(value, dict) or set(value) != keys or value['schema'] != 'p1-s35-http-identity-v1':
        raise ValueError('unresolved or invalid S35 identity schema')
    for name, minimum, maximum in [('runner_pid', 2, 2147483647),
                                   ('runner_starttime', 1, (1 << 63) - 1)]:
        if type(value[name]) is not int or not minimum <= value[name] <= maximum:
            raise ValueError('unresolved or invalid ' + name)
    if value['host_boot_id'] != BOOT or not isinstance(value['start_utc'], str):
        raise ValueError('unresolved or invalid boot/start identity')
    if not re.fullmatch(r'\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ', value['start_utc']):
        raise ValueError('unresolved or invalid start UTC')
    started = dt.datetime.strptime(value['start_utc'], '%Y-%m-%dT%H:%M:%SZ')
    if started <= dt.datetime(2026, 12, 19, 2, 8, 47):
        raise ValueError('S35 must follow the recorded S34 closure')
    return raw, {key: value[key] for key in keys if key != 'schema'}


def module(name, directory):
    path = directory / name
    data = bounded(path)
    if digest(data) != MODULES[name]:
        raise ValueError('inherited module SHA256 mismatch: ' + name)
    loaded = types.ModuleType('_s35_' + path.stem)
    loaded.__file__ = str(path)
    exec(compile(data, str(path), 'exec'), loaded.__dict__)
    return loaded, data


def bound_launch(directory, config_path, raw, *, required=False):
    launch_path = directory / 'launch.json'
    if not launch_path.exists():
        if required:
            raise ValueError('owned S35 launch contract is missing')
        return
    launch = json.loads(bounded(launch_path))
    if (config_path != directory / 'identity.json'
            or launch.get('schema') != 'p1-s35-observation-loop-v1'
            or launch.get('identity_sha256') != digest(raw)
            or launch.get('observer_sha256') != digest(bounded(directory / 'observer.py'))
            or launch.get('module_sha256') != MODULES
            or launch.get('base_url') != BASE_URL
            or (launch.get('interval_seconds'), launch.get('max_observations'),
                launch.get('wall_seconds')) != (INTERVAL, MAX_CALLS, WALL)):
        raise ValueError('owned S35 observation contract changed')


def observe(output, config_path, *, initial_head=False, opener=None):
    directory = Path(__file__).resolve().parent
    config_path = Path(config_path).absolute()
    raw, identity = configuration(config_path)
    bound_launch(directory, config_path, raw, required=Path(__file__).name == 'observer.py')
    reader, _ = module(READER, directory)
    reader.BASE_URL, reader.IDENTITY = BASE_URL, identity
    result = reader.observe(output, initial_head=initial_head, opener=opener)
    reader.save(Path(result['observation_dir']) / 's35-contract.json', reader.encoded({
        'schema': 'p1-s35-http-observation-v1', 'base_url': BASE_URL,
        'identity': identity, 'identity_sha256': digest(raw), 'reader_sha256': MODULES[READER],
        'physical_frame_claimed': False, 'process_liveness_claimed': False}))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', nargs='?', default='once', choices=('once', 'start', '_run'))
    parser.add_argument('--identity-config', type=Path,
                        default=Path(__file__).resolve().with_name('identity.json'))
    parser.add_argument('--output-root', type=Path, required=True)
    parser.add_argument('--initial-head', action='store_true')
    args = parser.parse_args()
    os.umask(0o077)
    try:
        if args.mode == 'once':
            result = observe(args.output_root, args.identity_config, initial_head=args.initial_head)
            print(json.dumps(result, separators=(',', ':')))
            return 0 if result['validated'] else 2
        if args.initial_head:
            raise ValueError('initial head is available only in explicit once mode')
        raw, identity = configuration(args.identity_config)
        directory = Path(__file__).resolve().parent
        bound_launch(directory, args.identity_config.absolute(), raw, required=args.mode == '_run')
        loop, loop_data = module(LOOP, directory)
        _, reader_data = module(READER, directory)
        wrapper = bounded(Path(__file__).resolve())
        loop.OBSERVER_SHA = digest(wrapper)
        loop.INTERVAL, loop.MAX_CALLS, loop.WALL = INTERVAL, MAX_CALLS, WALL
        output = args.output_root.absolute()
        if output != output.resolve():
            raise ValueError('output root must be canonical')
        if 'microsoft' not in Path('/proc/sys/kernel/osrelease').read_text().lower():
            raise ValueError('detached observation requires WSL')
        if args.mode == '_run':
            if directory != output or not (output / 'launch.json').is_file():
                raise ValueError('internal mode requires its owned launch directory')
            return loop.run(output, output / 'observer.py')
        output.mkdir(mode=0o700, exist_ok=False)
        for name, data in [('observer.py', wrapper), (READER, reader_data),
                           (LOOP, loop_data), ('identity.json', raw)]:
            loop.save(output / name, data)
        loop.status(output / 'launch.json', {
            'schema': 'p1-s35-observation-loop-v1', 'created_utc': loop.utc(),
            'observer_sha256': digest(wrapper), 'identity_sha256': digest(raw),
            'identity': identity, 'base_url': BASE_URL, 'module_sha256': MODULES,
            'interval_seconds': INTERVAL, 'max_observations': MAX_CALLS,
            'wall_seconds': WALL, 'child_timeout_seconds': loop.CHILD_TIMEOUT})
        command = [sys.executable, '-I', '-B', str(output / 'observer.py'), '_run',
                   '--output-root', str(output)]
        with (output / 'loop.stdout').open('xb') as out, (output / 'loop.stderr').open('xb') as err:
            child = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=out, stderr=err,
                                     start_new_session=True, close_fds=True)
        receipt = {'pid': child.pid, 'output_root': str(output), 'command': command,
                   'created_utc': loop.utc(), 'identity': identity}
        loop.status(output / 'spawn.json', receipt)
        print(json.dumps(receipt))
        return 0
    except Exception as error:
        print(json.dumps({'validated': False, 'error': type(error).__name__ + ': ' + str(error)[:1000]}))
        return 2


if __name__ == '__main__':
    raise SystemExit(main())
