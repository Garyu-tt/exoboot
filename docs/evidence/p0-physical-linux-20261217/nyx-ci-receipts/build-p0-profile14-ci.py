#!/usr/bin/env python3
"""Measure only the two unmeasured legacy Profile14 CI variants, twice each."""
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import subprocess
import sys
import time
import types

ROOT = Path('/srv/mirbi/memory/projects/exoboot-skrillex-b130-20261217-cab492')
REPO = ROOT / 'exoboot-p0-ci-47862dbe'
COMMIT = '47862dbe3d097b8d97ebcf8e74e0f42cfa801fab'
SOURCE_BASE = '0bc476334cb1cb2ce09554523d420c6a3e4775f0'
EVIDENCE = ROOT / 'nyx-p0-ci-receipts/47862dbe3d09-two-variants'
HELPER = ROOT / 'build-exoboot-integration.py'
PINNED = ROOT / 'nyx-integration-matrix/8ecee23e1cfe-final/ledger.json'
CONFIGS = [
    ('profile14-diagnostic', 'EXO_R228_PROFILE14_DIAGNOSTIC=1'),
    ('profile14-cache-v3', 'EXO_R228_PROFILE14_CACHE_MMU=1'),
]


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def main():
    helper_bytes = HELPER.read_bytes()
    require(hashlib.sha256(helper_bytes).hexdigest() ==
            '76ebb90c1c4e17760f7dc08ed53110971163fa6fad56f8c2f019df0f42527c5f',
            'build helper differs from reviewed bytes')
    pinned_bytes = PINNED.read_bytes()
    require(hashlib.sha256(pinned_bytes).hexdigest() ==
            '1a89ffb691a3260cb86c0f43a0063de6ef28ed64463914363eb275112292f2a1',
            'historical toolchain receipt differs')
    helpers = types.ModuleType('verified_nyx_build_helpers')
    helpers.__file__ = str(HELPER)
    exec(compile(helper_bytes, str(HELPER), 'exec'), helpers.__dict__)
    helpers.REPO = REPO
    helpers.verify_source(COMMIT)
    require(not helpers.output(['git', 'status', '--porcelain'], cwd=REPO),
            'isolated checkout must start completely clean')
    changes = helpers.output(['git', 'diff', '--name-only', SOURCE_BASE, COMMIT],
                             cwd=REPO).splitlines()
    require(all(p == 'CONTINUITY.md' or p.startswith('docs/') for p in changes),
            'source changed after the reviewed P0 policy commit')
    EVIDENCE.mkdir(parents=True, exist_ok=False)
    ledger = EVIDENCE / 'ledger.json'
    env = os.environ.copy()
    for key in list(env):
        if key.startswith(('EXO_', 'EXOBOOT_')) or key in (
                'MAKEFLAGS', 'MFLAGS', 'MAKEOVERRIDES', 'GNUMAKEFLAGS',
                'CFLAGS', 'CPPFLAGS', 'LDFLAGS'):
            env.pop(key)
    env.update(DEVKITARM=str(helpers.DEVKIT), DEVKITPRO=str(helpers.DEPS / 'opt/devkitpro'),
               PATH=str(helpers.DEVKIT / 'bin') + ':' + str(helpers.DEPS / 'usr/bin') + ':' + env.get('PATH', ''),
               LC_ALL='C', TZ='UTC')
    report = {
        'schema': 1, 'status': 'RUNNING',
        'scope': 'two clean builds each of diagnostic and cache-v3; legacy trial-A selection',
        'physical_switch': 'not-run', 'deployment': 'not-run',
        'source_commit': COMMIT,
        'source_tree': helpers.output(['git', 'rev-parse', 'HEAD^{tree}'], cwd=REPO),
        'source_tracked_clean': True, 'repo': str(REPO),
        'production_source_base': SOURCE_BASE,
        'only_docs_and_continuity_changed_since_source_base': True,
        'driver': helpers.digest(Path(__file__)), 'verified_helpers': helpers.digest(HELPER),
        'pinned_toolchain_ledger': helpers.digest(PINNED),
        'started_utc': helpers.utc(), 'host': platform.platform(),
        'environment': {key: env[key] for key in ('DEVKITARM', 'DEVKITPRO', 'PATH', 'LC_ALL', 'TZ')},
        'toolchain': [], 'builds': [], 'reproducibility': {}}

    def save():
        temporary = ledger.with_suffix('.tmp')
        temporary.write_text(json.dumps(report, indent=2) + '\n')
        temporary.replace(ledger)

    save()
    try:
        pinned = json.loads(pinned_bytes)
        for tool in pinned['toolchain']:
            actual = helpers.digest(Path(tool['path']))
            require(actual['sha256'] == tool['sha256'] and actual['bytes'] == tool['bytes'],
                    'toolchain differs from pin: ' + tool['path'])
            report['toolchain'].append({**tool, **actual})
        save()
        for config, selected in CONFIGS:
            for run in (1, 2):
                helpers.verify_source(COMMIT)
                name = config + '-run' + str(run)
                relbuild = 'build/p0-ci-47862dbe/' + name
                relout = 'output/p0-ci-47862dbe/' + name
                build, output = REPO / relbuild, REPO / relout
                require(not build.exists() and not output.exists(), 'clean paths already exist: ' + name)
                flags = ['EXO_AB_TRIAL_HOLD=1', 'EXO_CCPLEX_CHECKED_POWER=1', selected]
                command = [str(helpers.DEPS / 'usr/bin/make'), '-j2', 'NYXECHO=echo',
                           'EXOBOOT_LINK_MAPS=1', 'BUILDDIR=../' + relbuild,
                           'OUTPUTDIR=../' + relout, *flags]
                log = EVIDENCE / (name + '.log')
                record = {'config': config, 'run': run, 'status': 'RUNNING',
                          'argv': command, 'flags': flags, 'cwd': str(REPO / 'nyx'),
                          'clean_build_directory_absent': True, 'started_utc': helpers.utc()}
                report['builds'].append(record)
                save()
                started = time.monotonic()
                try:
                    with log.open('x') as stream:
                        process = subprocess.run(command, cwd=REPO / 'nyx', env=env,
                            stdout=stream, stderr=subprocess.STDOUT, timeout=600)
                    record['returncode'] = process.returncode
                    require(process.returncode == 0, 'make failed: ' + str(process.returncode))
                    cflags = (build / '.cflags').read_text()
                    required = ['-DEXO_AB_TRIAL_HOLD', '-DEXO_CCPLEX_CHECKED_POWER',
                                '-DEXO_R228_PROFILE14_LAB', '-DEXO_R228_PROFILE14_DIAGNOSTIC']
                    if config == 'profile14-cache-v3':
                        required.append('-DEXO_R228_PROFILE14_CACHE_MMU')
                    for flag in required:
                        require(flag in cflags.split(), 'compiled flags lack ' + flag)
                    require('EXO_R228_PROFILE14_TRIAL_B' not in cflags,
                            'legacy CI image unexpectedly selects trial B')
                    record['compiled_cflags'] = cflags.strip()
                    record['artifacts'] = {key: helpers.digest(path) for key, path in (
                        ('nyx.bin', output / 'nyx.bin'), ('nyx.elf', build / 'nyx.elf'),
                        ('nyx.map', build / 'nyx.map'), ('.cflags', build / '.cflags'))}
                    record['link_checks'] = helpers.link_checks(config, build, env)
                    helpers.verify_source(COMMIT)
                    record['status'] = 'PASS'
                except Exception as error:
                    record.update(status='FAIL', error=str(error))
                finally:
                    record.update(seconds=round(time.monotonic() - started, 3), finished_utc=helpers.utc())
                    if log.exists():
                        record['log'] = helpers.digest(log)
                        cleaned = re.sub(r'\x1b\[[0-9;]*[A-Za-z]', '', log.read_text(errors='replace'))
                        record['warnings'] = [line for line in cleaned.splitlines() if 'warning:' in line]
                        record['errors'] = [line for line in cleaned.splitlines() if 'error:' in line]
                    save()
                require(record['status'] == 'PASS', 'stopped after failed build: ' + name)
            rows = [r for r in report['builds'] if r['config'] == config]
            equal = {key: rows[0]['artifacts'][key]['sha256'] == rows[1]['artifacts'][key]['sha256']
                     for key in ('nyx.bin', 'nyx.elf', 'nyx.map')}
            report['reproducibility'][config] = {
                'status': 'PASS' if equal['nyx.bin'] and equal['nyx.elf'] else 'FAIL',
                'equal_sha256': equal, 'required_match': ['nyx.bin', 'nyx.elf'],
                'note': 'Map records distinct clean-build paths; it is not a binary reproducibility criterion.'}
            save()
            require(report['reproducibility'][config]['status'] == 'PASS', 'clean-build mismatch: ' + config)
        helpers.verify_source(COMMIT)
        report['source_tracked_clean_after'] = True
        report['status'] = 'PASS'
    except Exception as error:
        report.update(status='FAIL', error=str(error))
    finally:
        report['finished_utc'] = helpers.utc()
        save()
        print(json.dumps({'status': report['status'], 'ledger': str(ledger),
                          'error': report.get('error')}), flush=True)
    return 0 if report['status'] == 'PASS' else 1


if __name__ == '__main__':
    sys.exit(main())
