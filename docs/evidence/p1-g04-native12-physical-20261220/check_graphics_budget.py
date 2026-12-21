#!/usr/bin/env python3
"""Short, offline CLI controls against the packaged AArch64 linux_direct16 ELF."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import re
import resource
import subprocess
import sys


HERE = Path(__file__).resolve().parent
SOURCE = 'b07c558d088ac2936671c63c0e446a9848264996'
OLD_SOURCE = 'eb8e343d44fd297e2dee77eefabb5450288d1913'
OLD_ELF = '998ab0ae0b6114ffab5d679d74b130df420ebb5697c20d87a19a94f915198ab5'
PINS = {
    'runtime/preflight-bzImage': 'ce9149c00b179bbff813c0f33dbd2e255b4da5239ad41a64e3226130e16c4818',
    'runtime/preflight-initrd': 'a83dd0ccbffe39d071cc317ddf6e97f5c6b1c87af91919271f9fa140b0508c6c',
    'fixed-cache-diagnostics/synthetic': '68042fd9ef168cdf12b1a3d03b2b180536dff7b9b3af35b856d7607a56a07b42',
}
EXT, GPU = '--extended-boot-budget', '--graphics-boot-budget'
LIMITS = {EXT: (8000000000, 1100000), GPU: (12000000000, 1650000)}
CAP = '--max-calls=1650000'
TIMEOUT = 6


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run(build, legacy, commit):
    root = build.parent.parent
    r = build / 'runtime'
    egl = root / 'p1-host-egl-probe-20261218-v1/build-v2/runtime'
    virgl = root / 'p1-host-virgl-probe-20261218-v1/build-v1/runtime'
    loader = egl / 'lib/ld-linux-aarch64.so.1'
    qemu = Path('/usr/bin/qemu-aarch64')
    binary = r / 'bin/linux_direct16'
    receipt = json.loads((build / 'bundle-receipt.json').read_text())
    manifest = json.loads((r / 'MANIFEST.json').read_text())
    assert sha(r / 'MANIFEST.json') == receipt['manifest_sha256']
    assert receipt['skrillex_commit'] == manifest['skrillex_commit'] == (OLD_SOURCE if legacy else commit)
    assert manifest['skrillex_tree'] == receipt['skrillex_tree']
    assert sha(binary) == receipt['binary_sha256'] and (sha(binary) == OLD_ELF) == legacy
    assert manifest['guest_modified'] is False and manifest['physical_execution'] is False
    assert manifest['native_cache']['profile'] == 'dense-two-way' and receipt['fixed_cache_diagnostics_version'] == 2
    assert sha(loader) == 'de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b'
    assert sha(egl / 'MANIFEST.json') == manifest['base_egl_manifest_sha256']
    assert sha(virgl / 'MANIFEST.json') == manifest['base_virgl_manifest_sha256']
    for path, digest in PINS.items():
        file = build / path
        assert file.is_file() and not file.is_symlink() and sha(file) == digest, path
    stub = r / 'preflight-bzImage'
    initrd = r / 'preflight-initrd'
    rep = build / 'fixed-cache-diagnostics/synthetic'
    assert initrd.read_bytes() == b'I'
    prefix = [str(qemu), '-cpu', 'cortex-a57', str(loader), '--inhibit-cache', '--library-path',
              f'{r}/lib:{virgl}/lib:{egl}/lib', str(binary)]
    rows = []

    def probe(name, budget, *opts, kind='usage'):
        kernel = rep if kind in ('call', 'retire') else (initrd if kind == 'header' else stub)
        args = [str(kernel), str(initrd), '32', str(budget), 'native', *opts, '--runtime-stats']
        result = subprocess.run(prefix + args, cwd=HERE, stdin=subprocess.DEVNULL, capture_output=True,
                                env={'PATH': '/usr/bin:/bin', 'LC_ALL': 'C', 'TMPDIR': str(HERE)},
                                timeout=TIMEOUT)
        lines = result.stderr.decode().splitlines()
        row = dict(name=name, args=args, expected=kind, rc=result.returncode, stdout_hex=result.stdout.hex(),
                   stderr_sha256=hashlib.sha256(result.stderr).hexdigest(), stderr=lines)
        rows.append(row)
        usage = [s for s in lines if s.startswith('Usage: ')]
        budget_lines = [s for s in lines if '-boot-budget retired-limit=' in s]
        stops = [s for s in lines if s.startswith('stop=')]
        stats = [s for s in lines if s.startswith('runtime-stats ')]
        fixed = [s for s in lines if s.startswith('fixed-cache-stats ')]
        header_error = 'Unsupported or invalid relocatable bzImage/initrd' in lines
        if kind == 'usage':
            assert result.returncode == 2 and not result.stdout and len(usage) == 1, row
            assert (GPU in usage[0]) != legacy and EXT in usage[0], row
            assert not (budget_lines or header_error or stops or stats or fixed), row
            return
        assert not usage, row
        expected = []
        for flag, (retired, calls) in LIMITS.items():
            if flag in opts:
                cap = next((x.split('=')[1] for x in opts if x.startswith('--max-calls=')), str(calls))
                expected.append(f'{flag[2:]} retired-limit={retired} call-limit={calls} requested={budget} max-calls={cap}')
        assert budget_lines == expected, row
        if kind == 'header':
            assert result.returncode == 2 and not result.stdout and header_error and not (stats or fixed or stops), row
            return
        assert result.returncode == 3 and not header_error and len(stops) == len(stats) == len(fixed) == 1, row
        retired, calls, rip = {'hlt': (8, 1, '0000000001000218'), 'call': (3, 1, '000000000100020c'),
                               'retire': (4, 4, '000000000100020e')}[kind]
        reason = 'guest halted until an eligible interrupt' if kind == 'hlt' else 'guest instruction budget exhausted'
        assert result.stdout == (b'cI' if kind == 'hlt' else b''), row
        assert stops[0].startswith(f'stop={reason} rip={rip} retired={retired} ') and f' calls={calls} ' in stops[0], row
        assert lines.count('runner-call limit reached') == int(kind == 'call'), row
        for line in (stats[0], fixed[0]):
            fields = dict(pair.split('=', 1) for pair in line.split()[1:])
            assert (fields['final'], fields['retired'], fields['calls']) == ('1', str(retired), str(calls)), row
            if line == stats[0]:
                assert fields['mode'] == 'native' and fields['results'] == str(calls) and fields['rip'] == rip, row
                assert fields['accounting-fault'] == fields['counter-overflow'] == '0' and int(fields['native-blocks']) > 0, row
            else:
                assert fields['version'] == '2' and fields['overflow'] == '0', row

    # All rejected combinations must fail during option parsing, before image validation.
    probe('default-retired-plus-one', 3200000001)
    probe('default-calls-plus-one', 100, '--max-calls=440001')
    probe('extended-retired-plus-one', 8000000001, EXT)
    probe('extended-calls-plus-one', 100, EXT, '--max-calls=1100001')
    probe('graphics-retired-without-opt-in', 12000000000)
    probe('graphics-calls-without-opt-in', 100, CAP)
    probe('graphics-retired-with-extended', 12000000000, EXT)
    probe('graphics-calls-with-extended', 100, CAP, EXT)
    probe('default-ceiling', 3200000000, '--max-calls=440000', kind='hlt')
    probe('extended-ceiling', 8000000000, EXT, '--max-calls=1100000', kind='hlt')
    if legacy:
        probe('legacy-rejects-new-flag', 12000000000, GPU, CAP)
        probe('legacy-rejects-new-flag-small', 100, GPU)
    else:
        probe('graphics-retired-plus-one', 12000000001, GPU)
        probe('graphics-calls-plus-one', 100, GPU, '--max-calls=1650001')
        probe('graphics-calls-plus-one-first', 100, '--max-calls=1650001', GPU)
        probe('zero-calls', 100, GPU, '--max-calls=0')
        probe('duplicate-calls', 100, CAP, GPU, CAP)
        probe('duplicate-graphics', 100, GPU, GPU)
        probe('mixed-graphics-first', 100, GPU, EXT)
        probe('mixed-extended-first', 100, EXT, GPU)
        probe('valid-options-invalid-header', 12000000000, GPU, CAP, kind='header')
        probe('graphics-default-calls', 12000000000, GPU, kind='hlt')
        probe('graphics-explicit-calls', 12000000000, GPU, CAP, kind='hlt')
        probe('graphics-explicit-calls-first', 12000000000, CAP, GPU, kind='hlt')
    flag = EXT if legacy else GPU
    probe('small-call-limit', 20000, flag, '--max-calls=1', kind='call')
    probe('small-call-limit-first', 20000, '--max-calls=1', flag, kind='call')
    probe('small-retire-limit', 4, flag, kind='retire')
    assert sha(binary) == receipt['binary_sha256'] and all(sha(build / n) == h for n, h in PINS.items())
    return {'schema': 'local-replay-budget-check-v1', 'scope': 'legacy-negative-control' if legacy else 'graphics-opt-in',
            'physical_execution': False, 'linux_boot': False, 'graphics_budget_accepted': not legacy,
            'commit': receipt['skrillex_commit'], 'tree': receipt['skrillex_tree'], 'binary_sha256': sha(binary),
            'script_sha256': sha(Path(__file__)), 'qemu_sha256': sha(qemu), 'loader_sha256': sha(loader),
            'manifest_sha256': sha(r / 'MANIFEST.json'), 'fixture_sha256': PINS, 'argv_prefix': prefix,
            'timeout_per_case_seconds': TIMEOUT, 'count': len(rows), 'cases': rows, 'pass': True}


if __name__ == '__main__':
    if not __debug__:
        sys.exit('Python assertions must be enabled')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', type=Path, help='completed private build-01 directory')
    parser.add_argument('--legacy-control', action='store_true', help='only for the pinned Native11 pre-change ELF')
    parser.add_argument('--commit', default=SOURCE, help='reviewed full candidate commit ID')
    args = parser.parse_args()
    assert re.fullmatch('[a-f0-9]{40}', args.commit)
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    os.nice(19)
    print(json.dumps(run(args.build.resolve(strict=True), args.legacy_control, args.commit), indent=2))
