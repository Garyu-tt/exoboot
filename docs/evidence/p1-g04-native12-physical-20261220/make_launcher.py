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
BASE = (HERE.parent / 'p1-g03-native11-physical-20261219'
        / 'launch_stock_gpu_g03.sh')
SOURCE = 'b07c558d088ac2936671c63c0e446a9848264996'
TREE = '124d4b2ffa04a6477a35fb72b3f13507f143be2a'
BUILDER = 'c7ca0feda86b6cb86e9f4724618ed055da66d092'
TESTS = {
    'x64-sse-scalar-moves': ('movd-01', b'Legacy scalar/packed moves USIR PASS cases=8598\n'
                            b'Legacy scalar/packed moves AArch64 PASS cases=8598\n'),
    'x64-system-stack': ('tls-call-01', b'AMD64 TLS CALL rel32, 64-bit return, prefix bounds and precise restart: PASS (USIR)\n'
                         b'AMD64 TLS CALL rel32, 64-bit return, prefix bounds and precise restart: PASS (AArch64)\n'),
}
G03 = 'e9c923aff22470fb5d56cfe8c6c7c1e2f7d246be1732660c5eda9b265ceb0463'
G03_ARGV = '2cef41a060d2ff836a2849dd9d57492f7e8a98e79fd9cb53381ab8122ae64bdd'
OLD_RUNNER = '998ab0ae0b6114ffab5d679d74b130df420ebb5697c20d87a19a94f915198ab5'
OLD_SOURCE = 'eb8e343d44fd297e2dee77eefabb5450288d1913'
OLD_TREE = 'c55520da489697983255c5db4d6cdce1b2e32bf4'
# Final files in p1-g03-prep-12-01/proof-20261220T003616.768020Z/snapshot.json.
# Match those bytes on the Switch without packing or sending the sample.
TERMINAL = {
    'raw-status': (2, '1121cfccd5913f0a63fec40a6ffd44ea64f9dc135c66634ba001d10bcf4302a2'),
    'end.utc': (21, 'c319806b21f6ca3e84648fcb098e7999e4f7b9c5308bab940d32d07310b674da'),
    'completion.json': (119, '054c9f4067f11c6de6d97f4e89738a71739d9538b5f2bcd5df5bd67c05b4eaa0'),
    'serial.log': (75168, 'fef469b304c08a2718d3654af7549b51835b92f0257497f70bb75e05ca452ce5'),
    'runner.log': (5848316, '7531a52643ed9bfae71f396087f4627bdf5063a4544fa7f61cb2fc3f709d499f'),
    'memory-samples.tsv': (19501, '19ed9a561a25d471551bcec3534507d767edea6e8ee75874dfad992c038aa927'),
}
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


def native12(raw, expected):
    """Validate a separately reviewed list of physical results and binary pins."""
    require(digest(raw) == hex_id(expected, 64), 'contract SHA-256 mismatch')
    data = json.loads(raw, object_pairs_hook=unique)
    keys(data, 'schema source tree builder libraries_unchanged runtime controls')
    require(data['schema'] == 'g04-native12-pins-v1' and data['libraries_unchanged'] is True,
            'require Native12 audit with unchanged shared libraries')
    for key in ('source', 'tree', 'builder'):
        hex_id(data[key], 40)
    runtime = file_pin(data['runtime'])
    require(data['source'] != OLD_SOURCE and data['tree'] != OLD_TREE
            and data['runtime']['sha256'] != OLD_RUNNER, 'stale Native11 build')
    require((data['source'], data['tree'], data['builder']) == (SOURCE, TREE, BUILDER),
            'wrong release')
    require(type(data['controls']) is list and len(data['controls']) == len(TESTS),
            'require both physical controls')
    success = digest(b'0\n')
    lines, runs, binaries = [], set(), {}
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
        lines += [
            f'    private_dir "$N/{run}" &&',
            f'    sealed "$N/{name}" {pin} && [ -x "$N/{name}" ] &&',
            f'    sealed "$N/{run}/run.status" 2 {success} &&',
            f'    sealed "$N/{run}/run.stdout" {file_pin(item["stdout"])} &&',
            f'    sealed "$N/{run}/run.stderr" 0 {digest(b"")} &&',
        ]
    return data, runtime, '\n'.join(lines)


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


def generate(original, raw=None, expected=None):
    require(digest(original) == G03, 'unrecognized G03 launcher')
    script = original.decode('ascii')
    require(digest(argv(script)) == G03_ARGV, 'unexpected G03 argv')
    if raw is None:
        require(expected is None, 'missing contract')
        data = dict(source='@SOURCE@', tree='@TREE@', builder='@BUILDER@',
                    runtime={'sha256': '@RUNTIME_SHA256@'})
        runtime = '@RUNTIME_BYTES@ @RUNTIME_SHA256@'
        controls = '    false && # @PHYSICAL_CONTROLS@'
        expected = '@CONTRACT_SHA256@'
        script = once(script, 'set -u\n', "echo 'G04_REFUSED unresolved_contract' >&2\nexit 2\nset -u\n")
    else:
        data, runtime, controls = native12(raw, expected)

    script = script.replace('G03', 'G04').replace('g03', 'g04').replace('native11', 'native12')
    script = once(script, 'PRE=/run/p0/p1-stock-gpu-g02-01/sample-g02',
                  'PRE=/run/p0/p1-stock-gpu-g03-01/sample-g03')
    script = once(script, 'ARCH=/run/p0/p1-stock-gpu-g02-01/export-final-02/g02-final-02.tar.gz\n', '')
    script = once(script, 'WALL=14400', f'WALL={WALL}')
    script = once(script, 'identity() {', r'''ram_dir() {
    # Linux tmpfs and ramfs, including the initramfs root.
    case "$("$B" stat -f -c %t "$1")" in
        1021994|01021994|858458f6|ffffffff858458f6) return 0 ;;
        *) return 1 ;;
    esac
}
previous() {
    private_dir "$PRE" &&
    [ "$(val "$PRE/host-boot-id")" = "$BOOT" ] &&
    [ "$(val "$PRE/start.utc")" = 2026-12-19T21:35:29Z ] &&
    [ "$(val "$PRE/end.utc")" = 2026-12-20T00:35:12Z ] &&
    [ "$(val "$PRE/raw-status")" = 3 ] &&
    [ "$(val "$PRE/runner-pid")" = 24731 ] &&
    [ "$(val "$PRE/supervisor-pid")" = 24200 ] &&
    [ "$(val "$PRE/launcher-pid")" = 24200 ] &&
    [ "$(val "$PRE/memory-observer.pid")" = 24738 ] &&
    [ "$("$B" awk '{print $1}' "$PRE/runner-start.stat")" = 24731 ] &&
    [ "$(starttime "$PRE/runner-start.stat")" = 16894479 ] &&
    [ ! -e /proc/24731 ] && [ ! -e /proc/24200 ] && [ ! -e /proc/24738 ] &&
    [ ! -e "$PRE/raw-status.tmp" ] && [ ! -L "$PRE/raw-status.tmp" ] &&
    sealed "$PRE/launcher.sh" 10134 ''' + G03 + ' &&\n' +
                  f'    sealed "$PRE/argv.nul" 768 {G03_ARGV} &&\n' +
                  ' &&\n'.join(f'    sealed "$PRE/{name}" {size} {sha}'
                               for name, (size, sha) in TERMINAL.items()) +
                  '\n}\nidentity() {')
    start = script.index('    private_dir "$D" && private_dir "$PRE"')
    end = script.index('    [ -x "$R" ]', start)
    script = script[:start] + (
        '    private_dir "$D" && ram_dir "$D" && previous &&\n'
        '    private_dir "$N" && ram_dir "$N" &&\n' + controls +
        '\n    no_guest\n}\ninputs() {\n'
        f'    sealed "$R" {runtime} &&\n') + script[end:]
    script = once(script, '+8 evidence', '+16 evidence')
    script = once(script, 'required=1968*1024', 'required=1976*1024')
    script = once(script, '-lt 482', f'-lt {WALL // 30 + 2}')
    script = once(script, '1536 8000000000 native', f'1536 {RETIRED} native')
    script = once(script, '--extended-boot-budget --max-calls=1100000 --progress=4000000',
                  f'--graphics-boot-budget --max-calls={CALLS} --progress={PROGRESS}')
    script = once(script, r'retired_limit=8000000000\nmax_calls=1100000\n',
                  fr'retired_limit={RETIRED}\nmax_calls={CALLS}\nprogress={PROGRESS}\n')
    script = once(script, '> "$S/limits.txt"', '> "$S/limits.txt" || die limits')
    script = script.replace('[ ! -e "$S" ] && identity',
                            '[ ! -e "$S" ] && [ ! -L "$S" ] && identity')
    start = script.index("    printf 'source=")
    end = script.index('    snapshot "$S/admission"', start)
    contract = (fr"source={data['source']}\ntree={data['tree']}\nbuilder={data['builder']}\n"
                fr"runner_sha256={data['runtime']['sha256']}\ncontract_sha256={expected}\n"
                r"shared_libraries=native09_identical_native10_native11_native12_sha256sums\n")
    script = script[:start] + f'    printf \'{contract}\' > "$S/build-contract" || die contract\n' + script[end:]
    args = argv(script)
    script = once(script, ' || die argv\n',
                  f' || die argv\n    sealed "$S/argv.nul" {len(args)} {digest(args)} || die argv_seal\n')
    require('ARCH=' not in script and 'export-final' not in script and OLD_RUNNER not in script,
            'unresolved predecessor')
    return script.encode('ascii')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--base', type=Path, default=BASE)
    parser.add_argument('--contract', type=Path)
    parser.add_argument('--contract-sha256')
    args = parser.parse_args()
    pins = None if args.contract is None else args.contract.read_bytes()
    result = generate(args.base.read_bytes(), pins, args.contract_sha256)
    print(f'bytes={len(result)} sha256={digest(result)} '
          f'argv_sha256={digest(argv(result.decode("ascii")))} preview={pins is None}', file=sys.stderr)
    sys.stdout.buffer.write(result)


if __name__ == '__main__':
    main()
