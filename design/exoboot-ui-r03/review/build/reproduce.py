#!/usr/bin/env python3
"""Reproduce reviewed R03 Windows x64 binaries using an existing Linux SDK root.

No downloads, installation, Windows execution, USB access, or source changes.
Every build uses a new output tree. Invoke with --deps and --output; --repo is
optional when this file is inside the published repository.
"""
from pathlib import Path
import argparse
import datetime
import hashlib
import json
import os
import platform
import shutil
import signal
import subprocess
import sys
import time
import urllib.parse

EXPECTED = {
    'connect': {
        'gate': 'tools/exoboot/connect/review/R20_CONNECT.json',
        'gate_sha256': '8b87cc5abe8eba4b382489a220a612cca4e0bea8f045139f7bb00e2fd0177244',
        'main': 'ExobootConnect.exe',
        'main_sha256': '62380bf3ebe7fb4f4741b85cd971d5c9ea2f17a16622b4f9b8ada2acf1f1f502',
    },
    'companion': {
        'gate': 'tools/exoboot/companion/review/R20.json',
        'gate_sha256': '5071c46fb6ffc363272bbae8c14d90834a62ec1f3506936dcd7ac768196c444b',
        'main': 'ExobootCompanion.exe',
        'main_sha256': 'a5970906c32d54bea02f9023ad9d1034d3aa738e9228ad79d50afa2960740f8e',
    },
}
ROOT_REVIEW = '3e74af93f962b3cb2e19a8732250b0dd3963c1b64de9bd90b13cf58d76fd2dae'
PEER_REVIEW = '3ac947272fbcfbef66dca0d7dec614ade6606ff22694f57cc7f1aad1214752b7'
CONNECT_RUNNER = '575fdb0814415a95abd4d7f63cd44523b69693f2668823581818042bbb0aeae5'
DEPENDENCY_LOCK = '4f2b6153d72eb4163e6752f1aa9a16020557faa3c72ecc39c8525cc408a35d57'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def checked_path(root, name):
    path = root / name
    require(path.resolve().is_relative_to(root) and path.is_file() and not path.is_symlink(),
            'Missing or unsafe source input: ' + name)
    return path


def write_json(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, indent=2) + '\n')


def verify_project(repo, project):
    expected = EXPECTED[project]
    gate_path = checked_path(repo, expected['gate'])
    require(digest(gate_path) == expected['gate_sha256'], project + ': reviewed gate changed')
    gate = json.loads(gate_path.read_text())
    require(gate['approval_receipt_sha256'] == ROOT_REVIEW and
            gate['independent_review_sha256'] == PEER_REVIEW, 'R03 source approval mismatch')
    freeze_path = checked_path(repo, gate['freeze']['path'])
    require(digest(freeze_path) == gate['freeze']['sha256'], 'Source freeze changed')
    freeze = json.loads(freeze_path.read_text())
    files = gate['files'] if project == 'connect' else freeze['files']
    if project == 'connect':
        require(gate['status'] == 'PASS_SOURCE_REVIEW' and len(files) == gate['file_count'] == 22,
                'Connect source review is incomplete')
    else:
        require(gate['approved_for_preview_build'] is True and
                gate['source_sha256'] == freeze['source_sha256'], 'Companion source review is incomplete')
    names = set(files)
    names.update((expected['gate'], gate['freeze']['path']))
    for name, value in files.items():
        path = checked_path(repo, name)
        require(path.stat().st_size == value['bytes'] and digest(path) == value['sha256'],
                'Reviewed input changed: ' + name)
    for review in gate['reviews']:
        require(digest(checked_path(repo, review['path'])) == review['sha256'],
                'Reviewed receipt changed: ' + review['path'])
        names.add(review['path'])
    if project == 'connect':
        runner = checked_path(repo, 'tools/exoboot/connect/review/reproduce_server_build.py')
        require(digest(runner) == CONNECT_RUNNER, 'Original Connect build recipe changed')
        names.add(runner.relative_to(repo).as_posix())
    else:
        # These data files are copied by the original build_server.sh for its
        # license delivery. All compiler/script/resource inputs are above.
        names.add('tools/exoboot/companion/LICENSE')
        names.update(p.relative_to(repo).as_posix() for p in
                     (repo / 'tools/exoboot/companion/third_party/licenses').glob('*.txt'))
    return gate, sorted(names)


def run(command, cwd, logfile, env=None):
    argv = list(map(str, command))
    started = time.monotonic()
    with logfile.open('xb') as output:
        process = subprocess.Popen(argv, cwd=cwd, env=env, stdout=output,
                                   stderr=subprocess.STDOUT, start_new_session=True)
        try:
            code = process.wait(timeout=240)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGTERM)
            try:
                process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                os.killpg(process.pid, signal.SIGKILL)
                process.wait()
            code = 124
    result = {'argv': argv, 'exit_code': code, 'seconds': time.monotonic() - started,
              'log': str(logfile), 'log_sha256': digest(logfile)}
    require(code == 0, 'Build command failed; preserved log: ' + str(logfile))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--repo', type=Path, default=Path(__file__).resolve().parents[4])
    parser.add_argument('--deps', type=Path, required=True,
                        help='Existing extracted SDKs and their pinned distribution archives')
    parser.add_argument('--output', type=Path, required=True, help='A new directory outside repo and deps')
    parser.add_argument('--project', choices=('both', 'connect', 'companion'), default='both')
    args = parser.parse_args()
    require(sys.platform.startswith('linux'), 'Cross-build recipe requires Linux')
    repo, deps, output = args.repo.resolve(), args.deps.resolve(), args.output.resolve()
    require(not output.exists() and not output.is_relative_to(repo) and not output.is_relative_to(deps),
            '--output must be a new directory outside the source and SDK roots')
    projects = ('connect', 'companion') if args.project == 'both' else (args.project,)
    verified = {project: verify_project(repo, project) for project in projects}
    lock_path = checked_path(repo, 'tools/exoboot/companion/DEPENDENCIES.lock.json')
    require(digest(lock_path) == DEPENDENCY_LOCK, 'Reviewed dependency pins changed')
    pins = json.loads(lock_path.read_text())
    archives = []
    for name, pin in pins.items():
        if pin.get('vendored'):
            continue
        archive = deps / Path(urllib.parse.urlsplit(pin['url']).path).name
        require(archive.is_file() and digest(archive) == pin['sha256'], 'Pinned SDK archive mismatch: ' + name)
        require((deps / pin['directory']).is_dir(), 'Extracted SDK is absent: ' + name)
        archives.append({'name': name, 'version': pin['version'], 'sha256': pin['sha256']})
    output.mkdir(parents=True)
    result = {'status': 'RUNNING', 'started_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
              'host': platform.node(), 'platform': platform.platform(), 'repo': str(repo),
              'dependency_lock_sha256': digest(lock_path), 'sdk_archives': archives,
              'windows_executed': False, 'physical_device_operations': False, 'projects': {}}
    try:
        for project in projects:
            gate, names = verified[project]
            lane = output / project
            lane.mkdir()
            attempts = []
            for number in (1, 2):
                label = f'attempt{number:02d}'
                source = lane / ('source-' + label)
                for name in names:
                    original = checked_path(repo, name)
                    dest = source / name
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(original, dest)
                # Recheck every copied review/compiler input immediately before
                # using it, including the prior pre-project guard in CMake.
                verify_project(source, project)
                if project == 'connect':
                    command = [sys.executable, source / 'tools/exoboot/connect/review/reproduce_server_build.py',
                               '--base', lane, '--deps', deps, '--gate-sha256', EXPECTED[project]['gate_sha256'],
                               '--attempt', label, '--source-subdir', source.name]
                    command_record = run(command, lane, lane / (label + '-recipe.log'))
                    build = lane / 'build' / label
                else:
                    project_root = source / 'tools/exoboot/companion'
                    env = dict(os.environ, EXO_DEPS=str(deps))
                    command_record = run(['sh', project_root / 'scripts/build_server.sh'], lane,
                                         lane / (label + '-recipe.log'), env=env)
                    build = project_root / 'build-windows-x64'
                artifacts = {p.name: {'bytes': p.stat().st_size, 'sha256': digest(p)}
                             for p in sorted(build.glob('*.exe'))}
                require(len(artifacts) == (2 if project == 'connect' else 8),
                        'Incomplete configured target set: ' + project)
                require(artifacts.get(EXPECTED[project]['main'], {}).get('sha256') == EXPECTED[project]['main_sha256'],
                        'Main EXE differs from the reviewed R03 receipt: ' + project)
                attempts.append({'attempt': label, 'source': str(source), 'build': str(build),
                                 'command': command_record, 'artifacts': artifacts})
                write_json(lane / (label + '-result.json'), attempts[-1])
            require(attempts[0]['artifacts'] == attempts[1]['artifacts'], 'Clean-build output mismatch: ' + project)
            result['projects'][project] = {'status': 'PASS_TWO_CLEAN_BUILDS_EXACT',
                                           'gate_sha256': EXPECTED[project]['gate_sha256'], 'attempts': attempts}
        result['status'] = 'PASS_TWO_CLEAN_BUILDS_EACH'
    except Exception as error:
        result.update(status='FAILED', error=str(error))
        raise
    finally:
        result['finished_utc'] = datetime.datetime.now(datetime.timezone.utc).isoformat()
        write_json(output / 'reproducibility.json', result)
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
