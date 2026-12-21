#!/usr/bin/env python3
"""Generate LF bytes offline. The default preview exits before any device checks."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
from string import Template
import sys

HERE = Path(__file__).resolve().parent
BASE = HERE.parent / 'p1-g05-native13-physical-20261220' / 'launch_stock_gpu_g05.sh'
SOURCE = '5cb0883777e67d136f34a49ddf9641c0df5a9669'
TREE = '252002d29409124d0b0aab2756d820aa04ed52c7'
BUILDER = 'b594cfb14e521227debcc96c226199a3a5ab37c4'
TESTS = {
    'x64-sse-scalar-moves': ('movd-01', b'Legacy scalar/packed moves USIR PASS cases=8598\n'
                            b'Legacy scalar/packed moves AArch64 PASS cases=8598\n'),
    'x64-system-stack': ('tls-call-01', b'AMD64 TLS CALL rel32, 64-bit return, prefix bounds and precise restart: PASS (USIR)\n'
                         b'AMD64 TLS CALL rel32, 64-bit return, prefix bounds and precise restart: PASS (AArch64)\n'),
    'x64-sse-half-store': ('half-store-01', b'Legacy XMM half stores USIR PASS cases=4726\n'
                           b'Legacy XMM half stores AArch64 PASS cases=4726\n'),
}
G04_DIR = 'p1-g04-native12-physical-20261220'
G04_CLOSURE = '9dbb13b42ce4a52b0fe0d8a0c548510deedaee7245e50cc2c49a9527d0f39f4f'
G04_STAT = (251, 'bfd3096129edb6dcfd02145fd507a4b87d7373add3df0f9cb403ae4daba3529e')
G05 = '3237f285b88fe07b9211da9fad7ec4ec286036b30a67db133886d87f54eaad9a'
G05_ARGV = 'ec91876e23a370b66005be5fea7220d4fe96453581faf50b279c12d752653f20'
G05_PINS = '437ed85e3a59066089ea8645293f867273daa2f625929177ec2564d349afa617'
G05_CLOSURE = 'e8e76e4bc77566c982fc38d2cff77ae5ea35193692532e6cb76fdd5410f73993'
G06_ARGV = '186baaf276595883b63100c54bd0cad92c876f4c1a38c79781482626ba1241d3'
OLD_RUNNER = '1d906174bac7042dd616eb97834154f24b29b6a5564f5a307e214c81fab90cde'
OLD_SOURCE = 'ab142452824a8bb188074b397857ba9d6cce2f28'
OLD_TREE = 'c6c5089389064e635e48f0e9e6a0d48fb53c2f54'
BOOT = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'
# G04-START-0108.md and post-run inspection 0058.
RUNNER, TICK, SUPERVISOR, MONITOR = 6359, 18172235, 5753, 6366
START, END = '2026-12-20T01:08:26Z', '2026-12-20T03:45:22Z'
TERMINAL = ('raw-status', 'end.utc', 'completion.json', 'serial.log', 'runner.log',
            'memory-samples.tsv')
REFUSED = ('launcher.sh', 'supervisor.stat', 'supervisor.stderr', 'admission.memory',
           'final-admission.memory', 'final-admission.meminfo', 'build-contract')
# Everything created after the last admission check must be absent, including
# dangling symlinks. No G05 argument vector ever ran on the device.
NOT_STARTED = (
    'capture-01', 'argv.nul', 'argv.txt', 'environment.txt', 'limits.txt', 'input',
    'start.meminfo', 'start.mounts', 'start.uptime', 'start.utc', 'serial.log', 'runner.log',
    'runner-pid', 'runner-start.stat', 'runner.cmdline', 'runner.status', 'memory-observer.pid',
    'memory-observer.stderr', 'memory-samples.tsv', 'end.meminfo', 'end.mounts', 'end.uptime',
    'end.utc', 'raw-status.tmp', 'raw-status', 'final-inputs.sha256', 'frame-counters.log',
    'completion.json')
G05_SUPERVISOR = 17631
GUEST_MIB, RESERVE_MIB, EXTRA_MIB = 1280, 440, 16
REQUIRED_MIB = GUEST_MIB + RESERVE_MIB + EXTRA_MIB
WALL, RETIRED, CALLS, PROGRESS = 24000, 12000000000, 1650000, 8000000


def digest(data):
    return hashlib.sha256(data).hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def unique(pairs):
    out = {}
    for key, value in pairs:
        require(key not in out, 'duplicate key')
        out[key] = value
    return out


def keys(obj, names):
    require(type(obj) is dict and set(obj) == set(names.split()), 'unexpected fields')


def hex_id(value, size):
    require(type(value) is str and re.fullmatch('[a-f0-9]{%d}' % size, value)
            and value != '0' * size, 'invalid digest')
    return value


def file_pin(obj):
    keys(obj, 'bytes sha256')
    require(type(obj['bytes']) is int and obj['bytes'] > 0, 'positive length required')
    return f"{obj['bytes']} {hex_id(obj['sha256'], 64)}"


def leaf(name):
    require(type(name) is str and re.fullmatch('[A-Za-z0-9][A-Za-z0-9._-]{0,127}', name)
            and name != 'linux_direct16', 'invalid control path')
    return name


def native14(raw, expected, old):
    """Validate a separately reviewed list of physical results and binary pins."""
    require(all((SOURCE, TREE, BUILDER)), 'unreviewed Native14 release')
    require(0 < len(raw) <= 8192, 'contract size')
    require(digest(raw) == hex_id(expected, 64), 'contract SHA-256 mismatch')
    data = json.loads(raw, object_pairs_hook=unique)
    keys(data, 'schema source tree builder libraries_unchanged runtime controls')
    require(data['schema'] == 'g06-native14-pins-v1' and data['libraries_unchanged'] is True,
            'require Native14 audit with unchanged shared libraries')
    for key in ('source', 'tree', 'builder'):
        hex_id(data[key], 40)
    runtime = file_pin(data['runtime'])
    require(data['source'] != OLD_SOURCE and data['tree'] != OLD_TREE
            and data['runtime']['sha256'] != OLD_RUNNER, 'stale Native13 build')
    require((data['source'], data['tree'], data['builder']) == (SOURCE, TREE, BUILDER),
            'wrong release')
    require(type(data['controls']) is list and len(data['controls']) == len(TESTS),
            'require three physical controls')
    success = digest(b'0\n')
    lines, runs, binaries, origins = [], set(), {}, {}
    prior = {item['name']: item for item in old['controls']}
    previous = {item['binary']['sha256'] for item in old['controls']}
    require(data['runtime']['sha256'] not in previous | {
        '25eb13ebdb1fb9d1b8c5edf0354fa2d91f90280a6c13e079b2e5b877ec9e8353',
        '998ab0ae0b6114ffab5d679d74b130df420ebb5697c20d87a19a94f915198ab5'},
        'stale or wrong runtime')
    for item in data['controls']:
        keys(item, 'name binary run status stdout stderr')
        name, run = leaf(item['name']), leaf(item['run'])
        require(name in TESTS and run == TESTS[name][0], 'unexpected control')
        output = TESTS[name][1]
        require(item['stdout'] == {'bytes': len(output), 'sha256': digest(output)},
                'unexpected test output')
        pin = file_pin(item['binary'])
        require(run not in runs and name != run and run not in binaries and name not in runs,
                'control path collision')
        require(binaries.setdefault(name, pin) == pin, 'inconsistent test binary')
        runs.add(run)
        require(type(item['status']) is int and item['status'] == 0, 'failed control')
        keys(item['stderr'], 'bytes sha256')
        require(type(item['stderr']['bytes']) is int and
                item['stderr'] == {'bytes': 0, 'sha256': digest(b'')}, 'nonempty control stderr')
        # Compare the entire record after validating types. A name match or
        # shared stdout alone must never authorize the existing Native13 result.
        reused = item == prior[name]
        require(reused or item['binary']['sha256'] not in previous, 'inconsistent prior executable')
        origins[name] = 'native13' if reused else 'native14'
        root = '$U' if reused else '$N'
        lines += [
            f'    private_dir "{root}/{run}" &&',
            f'    sealed "{root}/{name}" {pin} && [ -x "{root}/{name}" ] &&',
            f'    sealed "{root}/{run}/run.status" 2 {success} &&',
            f'    sealed "{root}/{run}/run.stdout" {file_pin(item["stdout"])} &&',
            f'    sealed "{root}/{run}/run.stderr" 0 {digest(b"")} &&',
        ]
    require(set(binaries) == set(TESTS), 'missing physical control')
    hashes = [data['runtime']['sha256']] + [x['binary']['sha256'] for x in data['controls']]
    require(len(set(hashes)) == len(hashes) and OLD_RUNNER not in hashes and
            all(len(set(sha)) > 1 and sha != digest(b'') for sha in hashes),
            'duplicate, stale or invalid executable seal')
    if 'native13' in origins.values():
        lines.insert(0, '    private_dir "$U" && ram_dir "$U" &&')
    return data, runtime, '\n'.join(lines), origins


def once(script, old, new):
    require(script.count(old) == 1, 'source anchor count for ' + old[:50])
    return script.replace(old, new)


def argv(script):
    """Expand only the fixed assignments and the runner's set command."""
    env = {}
    for assignment in script[script.index('B=/p0'):script.index('die()')].splitlines():
        key, value = assignment.split('=', 1)
        env[key] = Template(value).substitute(env)
    args = script.split('    set -- ', 1)[1].split('    printf', 1)[0].replace('\\\n', '')
    return b''.join(Template(token).substitute(env).encode('ascii') + b'\0'
                    for token in shlex.split(args))


def checked_json(path, expected):
    require(path.is_file() and not path.is_symlink() and path.stat().st_size <= 16384,
            'missing or oversized ' + path.name)
    raw = path.read_bytes()
    require(digest(raw) == expected, 'wrong ' + path.name)
    return json.loads(raw, object_pairs_hook=unique)


def read_prior(folder):
    old = checked_json(folder/'g05-native13-physical-pins.json', G05_PINS)
    require((old['source'], old['tree'], old['runtime']['sha256']) ==
            (OLD_SOURCE, OLD_TREE, OLD_RUNNER), 'G05 release')
    closure = checked_json(folder/'g05-closure.json', G05_CLOSURE)
    require(closure['schema'] == 'g05-admission-refused-v1' and
            closure['host_boot_id'] == BOOT and closure['runner_started'] is False and
            closure['supervisor_pid'] == closure['launcher_pid'] == G05_SUPERVISOR and
            closure['end_reason'] == 'G05_REFUSED final_memory' and
            closure['controls_passed'] == len(TESTS) and
            closure['admission_KiB'] >= closure['required_KiB'] == 1976 * 1024 and
            closure['final_admission_KiB'] == closure['required_KiB'] - 168 and
            set(closure['files']) == set(REFUSED), 'G05 refusal')
    complete = checked_json(folder.parent/G04_DIR/'g04-closure.json', G04_CLOSURE)
    identity = dict(host_boot_id=BOOT, runner_pid=RUNNER, runner_starttime=TICK, start_utc=START)
    require(complete['identity'] == identity and complete['end_utc'] == END and
            complete['raw_status'] == 3, 'G04 identity')
    files = {**complete['terminal_receipts'], **complete['terminal_files']}
    require(set(files) == set(TERMINAL), 'G04 terminal inventory')
    return old, files, closure


def refusal(original, closure):
    # 0067 recorded the supervisor's refusal and the seven sealed files.
    records = closure['files']
    def check(name, data):
        require(records[name] == dict(size=len(data), sha256=digest(data)), 'G05 ' + name)
    check('launcher.sh', original)
    check('supervisor.stderr', b'G05_REFUSED final_memory\n')
    for key, name in [('admission_KiB', 'admission.memory'),
                      ('final_admission_KiB', 'final-admission.memory')]:
        free, need = closure[key], closure['required_KiB']
        check(name, (f'general_free_KiB={free} required_KiB={need} '
                     f'margin_KiB={free - need}\n').encode())
    prior = original.split(b"    printf 'source=")[1].split(b"' >")[0]
    check('build-contract', b'source=' + prior.replace(b'\\n', b'\n'))
    lines = [
        '    private_dir "$F" && ram_dir "$F" && private_dir "$F/supervisor-once"',
        f'    [ ! -e /proc/{G05_SUPERVISOR} ]',
    ]
    for name, value in [('host-boot-id', BOOT), ('launcher.sha256', G05),
                        ('supervisor-pid', G05_SUPERVISOR), ('launcher-pid', G05_SUPERVISOR)]:
        raw = f'{value}\n'.encode()
        lines.append(f'    sealed "$F/{name}" {len(raw)} {digest(raw)}')
    for name in REFUSED:
        size, sha = records[name]['size'], records[name]['sha256']
        lines.append(f'    sealed "$F/{name}" {size} {sha}')
    lines.append('    [ "$(val "$F/supervisor.stderr")" = "G05_REFUSED final_memory" ]')
    # Include the directory and all files created by runner(), even if empty.
    body = 'refused_g05() {\n' + ' &&\n'.join(lines) + ' || return 1\n'
    return body + '    for entry in ' + ' '.join(NOT_STARTED) + '; do\n' + (
        '        [ ! -e "$F/$entry" ] && [ ! -L "$F/$entry" ] || return 1\n'
        '    done\n}\n')


def generate(original, raw=None, expected=None, *, evidence=None):
    require(digest(original) == G05, 'unrecognized G05 launcher')
    old, files, closure = read_prior(BASE.parent if evidence is None else evidence)
    script = original.decode('ascii')
    before = argv(script)
    require(digest(before) == G05_ARGV, 'unexpected G05 planned argv')
    for name in TERMINAL:
        size, sha = files[name]['size'], files[name]['sha256']
        require(f'    sealed "$PRE/{name}" {size} {sha}' in script, 'G04 ' + name)
    if raw is None:
        require(expected is None, 'missing contract')
        data = dict(source='@SOURCE@', tree='@TREE@', builder='@BUILDER@',
                    runtime={'sha256': '@RUNTIME_SHA256@'})
        runtime = '@RUNTIME_BYTES@ @RUNTIME_SHA256@'
        controls = '    false && # @PHYSICAL_CONTROLS@'
        origins = {k: '@CONTROL_SOURCE@' for k in TESTS}
        expected = '@CONTRACT_SHA256@'
        script = once(script, 'set -u\n', "echo 'G06_REFUSED unresolved_contract' >&2\nexit 2\nset -u\n")
    else:
        data, runtime, controls, origins = native14(raw, expected, old)

    script = script.replace('G05', 'G06').replace('g05', 'g06')
    script = once(script, '# native13 binary', '# native14 binary')
    script = once(script, 'N=/run/p0/p1-native13-physical-01',
                  'F=/run/p0/p1-stock-gpu-g05-01/sample-g05\n'
                  'U=/run/p0/p1-native13-physical-01\n'
                  'N=/run/p0/p1-native14-physical-01')
    script = once(script, 'identity() {', refusal(original, closure) + 'identity() {')
    script = once(script, 'ram_dir "$D" && previous &&', 'ram_dir "$D" && previous && refused_g05 &&')
    start = script.index('    private_dir "$N/movd-01"')
    end = script.index('\n    no_guest\n', start)
    script = script[:start] + controls + script[end:]
    script = once(script, f'sealed "$R" {file_pin(old["runtime"])}', f'sealed "$R" {runtime}')
    script = once(script, '1536 guest', '1280 guest')
    script = once(script, '+16 evidence, preserving', '+16 evidence +16 extra, preserving')
    script = once(script, 'required=1976*1024', f'required={REQUIRED_MIB}*1024')
    script = once(script, '1536 12000000000 native', '1280 12000000000 native')
    script = once(script, '--profile16', '--installed1280')
    script = once(script, 'ram_mib=1536', r'ram_mib=1280\nhosted_layout=installed1280')
    start = script.index("    printf 'source=")
    end = script.index('    snapshot "$S/admission"', start)
    contract = (fr"source={data['source']}\ntree={data['tree']}\nbuilder={data['builder']}\n"
                fr"runner_sha256={data['runtime']['sha256']}\ncontract_sha256={expected}\n"
                r"shared_libraries=native09_identical_native10_native11_native12_native13_native14_sha256sums\n")
    contract += ''.join(fr"control_{name}={origins[name]}\n" for name in TESTS)
    script = script[:start] + f'    printf \'{contract}\' > "$S/build-contract" || die contract\n' + script[end:]
    args = argv(script)
    expected_args = before.replace(b'/p1-native13-physical-01/', b'/p1-native14-physical-01/')
    expected_args = expected_args.replace(b'\0' + b'1536\0', b'\0' + b'1280\0')
    expected_args = expected_args.replace(b'--profile16\0', b'--installed1280\0')
    require(args == expected_args and digest(args) == G06_ARGV, 'unexpected G06 argv')
    script = once(script, f'sealed "$S/argv.nul" {len(before)} {G05_ARGV}',
                  f'sealed "$S/argv.nul" {len(args)} {G06_ARGV}')
    require(all(x not in script for x in ('g03', 'G03', '--profile16', '--disk-cow', OLD_RUNNER,
            OLD_SOURCE, OLD_TREE, G05_PINS)), 'stale settings')
    return script.encode('ascii')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--base', type=Path, default=BASE)
    parser.add_argument('--contract', type=Path)
    parser.add_argument('--contract-sha256')
    args = parser.parse_args()
    if args.contract is not None:
        require(args.contract.is_file() and not args.contract.is_symlink() and
                0 < args.contract.stat().st_size <= 8192, 'bounded contract file')
    pins = None if args.contract is None else args.contract.read_bytes()
    result = generate(args.base.read_bytes(), pins, args.contract_sha256, evidence=args.base.parent)
    print(f'bytes={len(result)} sha256={digest(result)} '
          f'argv_sha256={digest(argv(result.decode("ascii")))} preview={pins is None}', file=sys.stderr)
    sys.stdout.buffer.write(result)


if __name__ == '__main__':
    main()
