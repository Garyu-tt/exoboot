#!/usr/bin/env python3
"""Compile/run the real presenter callback control with a software Mesa pbuffer.

Header roots are explicit so existing dependency closures can be reused without
installing packages. The native device and EGLStream counter are test doubles;
this never opens a physical display or qualifies NVIDIA/guest rendering.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import resource
import signal
import subprocess
import time


def sha(data):
    return hashlib.sha256(data).hexdigest()


def no_core():
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cc', default='cc')
    parser.add_argument('--skrillex', type=Path, required=True)
    parser.add_argument('--epoxy-include', type=Path, required=True)
    parser.add_argument('--egl-include', type=Path, required=True)
    parser.add_argument('--virgl-include', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--baseline-ref', help='Optional older immutable Exoboot Git ref; must reproduce the missing clear classification')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--capture-once', action='store_true',
                        help='Run optional live-signal capture controls using the same Mesa fixture')
    args = parser.parse_args()
    if args.capture_once and args.baseline_ref:
        parser.error('--capture-once does not relabel the historical counter baseline')
    root = Path(__file__).resolve().parents[1]
    skr = args.skrillex.resolve()
    output = args.output.resolve()
    output.mkdir(exist_ok=False)
    records = []
    explicit_env = {'LIBGL_ALWAYS_SOFTWARE': '1', 'GALLIUM_DRIVER': 'llvmpipe',
                    'EGL_PLATFORM': 'surfaceless'}
    env = dict(os.environ, **explicit_env)

    def run(name, argv, expected=0, child_env=env):
        argv = [str(x) for x in argv]
        started = time.monotonic()
        result = subprocess.run(argv, cwd=root, env=child_env, capture_output=True,
                                timeout=30, preexec_fn=no_core)
        for label in ('stdout', 'stderr'):
            (output / (name + '.' + label)).write_bytes(getattr(result, label))
        records.append(dict(name=name, argv=argv, cwd=str(root), exit_code=result.returncode,
                            expected_exit_code=expected, elapsed_seconds=time.monotonic() - started,
                            stdout_sha256=sha(result.stdout), stderr_sha256=sha(result.stderr)))
        (output / 'commands.json').write_text(json.dumps(records, indent=2) + '\n')
        if result.returncode != expected:
            raise RuntimeError(name + ': unexpected exit ' + str(result.returncode) + '\n' + result.stderr.decode(errors='replace'))
        return result

    run('compiler', [args.cc, '--version'])
    includes = [args.epoxy_include.resolve(), args.egl_include.resolve(),
                args.virgl_include.resolve(), skr / 'include', skr / 'tools/virgl',
                skr / 'tools/linux', root / 'tools/p1']
    common = [args.cc, '-std=c11', '-Wall', '-Wextra', '-Werror', '-Wpedantic',
              '-ffunction-sections', '-fdata-sections'] + ['-I' + str(p) for p in includes]
    fixture = 'native_presenter_capture.c' if args.capture_once else 'native_presenter_counters.c'
    marker = b'native presenter capture: PASS' if args.capture_once else b'native presenter counters: PASS'
    sources = [root / 'tests' / fixture, root / 'tools/p1/native-presenter-geometry.c',
               skr / 'source/virtio_gpu.c']
    link = ['-Wl,--gc-sections', '-l:libepoxy.so.0', '-l:libEGL.so.1', '-lm']
    checked = sources + [root / 'tools/p1/native-virgl-presenter.c', root / 'tools/p1/native-virgl-presenter.h']
    if args.capture_once:
        checked += [root / 'tests/native_presenter_counters.c', root / 'tools/p1/replay-native-output.c']
    source_seals = {str(p): dict(bytes=p.stat().st_size, sha256=sha(p.read_bytes())) for p in checked}
    baseline = None
    if args.baseline_ref:
        before = output / 'baseline-source'; before.mkdir()
        baseline = {'ref': args.baseline_ref, 'files': {}}
        for name in ('native-virgl-presenter.c', 'native-virgl-presenter.h'):
            data = subprocess.check_output(['git', 'show', args.baseline_ref + ':tools/p1/' + name], cwd=root)
            (before / name).write_bytes(data)
            baseline['files'][name] = dict(bytes=len(data), sha256=sha(data))
        binary = output / 'baseline-counters'
        run('build-before', common + ['-O2', '-DP1_PRESENTER_SOURCE=' + json.dumps(str(before / 'native-virgl-presenter.c'))] + sources + link + ['-o', binary])
        result = run('before-control', [binary], -signal.SIGABRT)
        assert b'missing diagnostic:' in result.stderr
        assert b'native-presenter frame=1 producer=1 consumer=1 resource=0 cursor=0 readback=1\n' in result.stderr
        assert b'native-presenter close frames=1 success=1\n' in result.stderr
    binary = output / 'counters'
    run('build-after', common + ['-O2'] + sources + link + ['-o', binary])
    result = run('after-control', [binary])
    assert marker in result.stdout
    if args.sanitizers:
        binary = output / 'counters-sanitized'
        run('build-sanitized', common + ['-O1', '-g', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'] + sources + link + ['-o', binary])
        sanitizer_env = dict(env, ASAN_OPTIONS='detect_leaks=0:halt_on_error=1', UBSAN_OPTIONS='halt_on_error=1')
        result = run('sanitized-control', [binary], child_env=sanitizer_env)
        assert marker in result.stdout
    for path, seal in source_seals.items():
        assert sha(Path(path).read_bytes()) == seal['sha256']
    receipt = dict(schema='p1-native-presenter-counter-controls-v1', physical_execution=False,
                   scope='Actual presenter callbacks and portable GPU cleanup with Mesa pbuffer; native device and EGLStream counters replaced',
                   environment=explicit_env, source_seals=source_seals, baseline=baseline,
                   optimized_pass=True, asan_ubsan_pass=args.sanitizers,
                   capture_once_control=args.capture_once,
                   leak_check_claimed=False, records=records)
    (output / 'result.json').write_text(json.dumps(receipt, indent=2) + '\n')
    print(json.dumps(dict(commands=len(records), optimized_pass=True, asan_ubsan_pass=args.sanitizers,
                          original_reproduced=bool(baseline), physical_execution=False)))


if __name__ == '__main__':
    main()
