#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline CPU exercise of two separately compiled installed layouts and Hoag options."""
import argparse
from hashlib import sha256
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

REPLAY = '5c07490d63a170fb16f580be114fd974fb73076ecdbcd014936763cf74eeeb1c'
HEADERS = '3e0fac21fc257f2a4820338ca6390ff060948129dda286407da7b56cecc6c3c3'
OWNER = '5209e6c754e59ae398f76ff45cbec18bc3dadb39e0a80520a80b2e0edea73f7d'
OPTIONS = '7990ad22bb0edc349fb1ab38034b087ed172a49e3967cfe027c15ad6d590e485'
COMMAND = '0a8f0c8e4486d8f53292fc26f83ca60c8097cdb6ddc64ad4bef90f2d16bb7314'
PINS = {
    '1216': '1e004bd110bed874ebba6893af9e56933fbb1ee8d59a10c3601592fda8b51807',
    '1280': '5693e18403d864f8a50b65c9b91aa8793bc124a651aac06b655dff6aa0eff76f',
}
FLAGS = ('SKR_REPLAY_GPU_VIRGL SKR_REPLAY_HOST_OUTPUT SKR_REPLAY_INPUT_EVDEV SKR_REPLAY_NET_USER '
         'SKR_REPLAY_KERNEL_ZSTD SKR_X64_SYSTEM_CANONICAL_PAIR SKR_DIAGNOSTIC_PROBE_AMD64_V1 '
         'SKR_DIAGNOSTIC_FIXED_CACHE SKR_DIAGNOSTIC_GPU_SUBMITS').split()


def need(ok, what):
    if not ok:
        raise ValueError(what)


def read(path, pin):
    data = path.read_bytes()
    need(not path.is_symlink() and sha256(data).hexdigest() == pin, path.name)
    return data


def snapshot(exo, sk, d):
    ev = exo / 'docs/evidence'
    virtual = ev / 'p1-hoag-display-20261221/virtual'
    candidate = 'p1-stock-installed1280-candidate-20261220/candidate.py'
    for name, pin in [(candidate, 'df692708cbc41ec2b08cc27ee2b58b304317ccdcd3450e8584b8c3c564d16844'),
                      ('p1-guest-3d-interval-20261220/check_submits.py',
                       '7664bc65bda28a8fc617671c4d5099a693244365d1c130f81cf3f3f72525304e')]:
        (d/name).parent.mkdir()
        (d/name).write_bytes(read(ev/name, pin))
    spec = importlib.util.spec_from_file_location('reference', d/candidate)
    base = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(base)
    words = base.profile()
    need(len(words) == 30 and [words[i] for i in (7, 13, 22, 24)] ==
         ['1280', '--installed1280', '--disk-cow-limit-mib=128', '--gpu-output=720x1280:90'], 'base')
    (d/'hoag-virtual.h').write_bytes(read(virtual/'hoag-virtual.h', OPTIONS))
    (d/'native-presenter-geometry.h').write_bytes(read(exo/'tools/p1/native-presenter-geometry.h',
        '170c9de19520762958f5b1ace081dd05a7d4aadd69aa959294be47eaf7ff6df2'))
    patch = read(virtual/'hoag-virtual.patch', '4f8248e2495e613a0b8d60d032b929400a0302ca6077906817705246885e66fd')
    need(patch.count(b'!p1_hoag_options(options, &flip_y)') == 1, 'presenter option call')
    linux = sk / 'tools/linux'
    read(linux/'replay_installed1280.c', OWNER)
    src = read(linux/'replay.c', REPLAY)
    headers = {}

    def collect(data):
        for name in re.findall(rb'^\s*#include "([^"]+)"', data, re.M):
            name = name.decode('ascii')
            key = ('source/linux_direct_sha256.h' if name == '../../source/linux_direct_sha256.h'
                   else ('include/' if '/' in name else 'tools/linux/') + name)
            need(re.fullmatch(r'[\w/]+\.h', key) and not Path(key).is_absolute(), 'include path')
            if key not in headers:
                path = sk/key
                need(not path.is_symlink() and path.resolve().is_relative_to(sk), 'header source')
                headers[key] = path.read_bytes()
                collect(headers[key])

    collect(src)
    digest = sha256(b''.join(k.encode()+b'\0'+sha256(headers[k]).digest() for k in sorted(headers)))
    need(len(headers) == 42 and digest.hexdigest() == HEADERS, 'Skrillex header set')
    for key, data in headers.items():
        (d/key).parent.mkdir(parents=True, exist_ok=True)
        (d/key).write_bytes(data)
    return words, base.interval.PROBE, src.decode()


def fragment(src):
    need(src.count('replay_host_output_open(&host_output, output_options, stderr)') == 1, 'output handoff')
    # Keep the original declarations, number(), parser and pure MMIO command concatenation.
    code = (src[:src.index('static int distinct_input(')] +
            src[src.index('static int number('):src.index('static void put64(')] +
            src[src.index('int main(int argc,'):src.index('    size_t kernel_size = 0, initrd_size = 0;')] +
            src[src.index('    char cmdline[PAGE];'):src.index('    const uint32_t command_max =')])
    need(all(x not in code for x in ('read_input(', 'fopen(', '_open(', 'replay_execute(')), 'parser only')
    code = code.replace('int main(int argc,', '#include "hoag-virtual.h"\nint main(int argc,')
    # 2 is the untouched replay parser. 7 and 8 below are fixture-only results.
    return (code + r'''
    if (!installed_mode || profile16 || !paired_boot || mib != REPLAY_INSTALLED_MIB ||
        ram_size != mib * MIB || !native_kernel || !rtc_host || !serial_input || !runtime_stats ||
        !rng_seed_host || !code_fingerprint || !disk_zstd || !writable || !cow_path ||
        cow_limit != 128u * MIB || net_user || input_count != 2 || !custom ||
        gpu_api != 1 || gpu_software_test || gpu_device || !progress_interval ||
        length < 0 || (size_t)length >= sizeof cmdline) return 7;
    int flip = -1;
    if (!p1_hoag_options(output_options, &flip)) return 8;
    printf("%d %d %d %s %zu %" PRIu64 " %s %d\n%s", argc, maximum_argc, length,
           REPLAY_INSTALLED_NAME, ram_size, cow_limit, output_options, flip, cmdline);
    return 0;
}
''').encode()


def exercise(run, baseline, probe, ram):
    other = '1280' if ram == '1216' else '1216'
    w = baseline[:]
    opt, stale = '--installed'+ram, '--installed'+other
    w[7], w[13], w[24] = ram, opt, '--gpu-output=720x1280:0:wide-y'
    raw = ('\0'.join(w)+'\0').encode('ascii')
    need(len(raw) == 1046 and sha256(raw).hexdigest() == PINS[ram], 'wide-y arguments')
    budget = b'graphics-boot-budget retired-limit=12000000000 call-limit=1650000 requested=12000000000 max-calls=1650000'
    stderr = [probe.encode(), budget]
    for mode, flip in [('wide-y', 1), ('wide', 0)]:
        text = '720x1280:0:'+mode
        out = run(w[:24]+['--gpu-output='+text]+w[25:])
        need(out.returncode == 0 and out.stderr.splitlines() == stderr, 'CLI budget')
        row, lf, command = out.stdout.partition(b'\n')
        need(lf and row == f'26 31 404 installed{ram} {int(ram)<<20} 134217728 {text} {flip}'.encode(),
             'profile, sizes or presenter selection')
        need(len(command) == 404 and sha256(command).hexdigest() == COMMAND, 'guest command')

    # Changes are positional. In particular 1280 also occurs in the panel dimensions.
    def change(i, *args):
        return w[:i] + list(args) + w[i+1:]

    failures = [
        change(13), change(13, stale), change(13, opt, opt), change(13, opt, stale),
        change(13, stale, opt), change(13, opt, '--profile16'), change(13, '--profile16', opt),
        change(13, '--profile16'), change(7, other), change(7, '1536'), change(7, '0'+ram),
        change(7, str(int(ram)-1)), change(7, str(int(ram)+1)), change(6, '-'),
        w[:7]+[other]+w[8:13]+[stale]+w[14:], change(21), change(22), change(22, w[22], w[22]),
        change(22, '--disk-cow-limit-mib=0'), change(22, '--disk-cow-limit-mib=1025'),
        change(20, w[20].replace('-zstd=', '-rw=')), w[:20]+['--disk-rw=fixture']+w[23:],
        change(23), change(10, w[10], '--extended-boot-budget'), change(11, '--max-calls=1650001'),
        change(28, w[26]), change(24, w[24], baseline[24]), change(24, '--gpu-output='),
        change(24, '--gpu-output='+'x'*513), change(24, w[24], '--gpu-device=1')]
    for index, words in enumerate(failures):
        out = run(words)
        need(out.returncode == 2 and not out.stdout and out.stderr.startswith(probe.encode()+b'\nUsage: ')
             and out.stderr.count(('['+opt+']').encode()) == 1 and stale.encode() not in out.stderr,
             f'{ram} original CLI refusal {index}')
    policy = [change(22, '--disk-cow-limit-mib=127'), change(22, '--disk-cow-limit-mib=129'),
              w[:21]+w[23:], change(23, '--gpu-virgl=gles'), change(23, w[23], '--net-user')]
    invalid_view = [change(24), change(24, baseline[24]), change(24, '--gpu-output=720x1280:0'),
                    change(24, '--gpu-output=1280x720:0:wide-y'), change(24, w[24]+' ')]
    for rc, cases in [(7, policy), (8, invalid_view)]:
        for index, words in enumerate(cases):
            out = run(words)
            need(out.returncode == rc and not out.stdout and out.stderr.splitlines() == stderr,
                 f'{ram} fixture {rc} case {index}')
    return dict(layout_mib=int(ram), argv_nul_bytes=len(raw), argv_nul_sha256=PINS[ram],
                wide_y_flip=1, wide_control_flip=0, cli_rejections=len(failures),
                candidate_policy_mismatches=len(policy), option_rejections=len(invalid_view))


def inspect(exo, sk, scratch):
    need(len(os.sched_getaffinity(0)) == 1 and os.nice(0) == 19, 'use taskset and nice 19')
    results = []
    with tempfile.TemporaryDirectory(dir=scratch) as root:
        d = Path(root).resolve()
        baseline, probe, src = snapshot(exo, sk, d)
        code = fragment(src)
        env = dict(PATH='/usr/bin:/bin', LC_ALL='C', TMPDIR=str(d))
        for cc, emulator in [('gcc', []), ('clang', []),
                             ('aarch64-linux-gnu-gcc', ['qemu-aarch64', '-cpu', 'cortex-a57'])]:
            cmd = [cc, '-std=c11', '-Iinclude', '-Itools/linux', '-x', 'c', *['-D'+x for x in FLAGS]]
            macros = ['-DSKR_REPLAY_INSTALLED'+ram+'=1' for ram in PINS]
            clash = subprocess.run(cmd+macros+['-fsyntax-only', '-'], input=code, capture_output=True,
                                   cwd=d, env=env, timeout=30)
            need(clash.returncode == 1 and b'Select exactly one installed replay layout' in clash.stderr,
                 'dual macro refusal')
            records = []
            for ram, macro in zip(PINS, macros):
                exe = d / ('parser'+ram)
                subprocess.run(cmd+[macro]+(['-static'] if emulator else [])+['-', '-o', exe],
                               input=code, cwd=d, env=env, timeout=30, check=True)

                def run(words):
                    return subprocess.run([*emulator, exe, *words[5:]], capture_output=True, timeout=8,
                                          cwd=d, env=env)

                records.append(exercise(run, baseline, probe, ram))
            results.append(dict(cc=cc, emulator=emulator, simultaneous_layouts_rejected=True, cases=records))
    return dict(parser_and_option_fixture_only=True, physical_evidence=False, guest_started=False,
                replay_sha256=REPLAY, header_set_sha256=HEADERS, owner_source_sha256=OWNER,
                hoag_options_sha256=OPTIONS, guest_command_sha256=COMMAND, guest_command_bytes=404,
                cow_limit_bytes=128 << 20, argc=26, maximum_argc=31, results=results)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exoboot', required=True, type=Path)
    parser.add_argument('--skrillex', required=True, type=Path)
    parser.add_argument('--scratch', default=Path(__file__).resolve().parent, type=Path)
    args = parser.parse_args()
    print(json.dumps(inspect(args.exoboot.resolve(), args.skrillex.resolve(), args.scratch.resolve()),
                     indent=2, sort_keys=True))
