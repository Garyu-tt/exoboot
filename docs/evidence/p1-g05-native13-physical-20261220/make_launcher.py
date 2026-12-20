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
BASE = (HERE.parent / 'p1-g04-native12-physical-20261220' / 'launch_stock_gpu_g04.sh')
# Native13 source-admission.json, SHA-256
# 9f13a7242f0eaf47343d8297a5098bd48ce7d5787479c2c98dca19662f4af7ac
SOURCE = 'ab142452824a8bb188074b397857ba9d6cce2f28'
TREE = 'c6c5089389064e635e48f0e9e6a0d48fb53c2f54'
BUILDER = 'c7ca0feda86b6cb86e9f4724618ed055da66d092'
TESTS = {
    'x64-sse-scalar-moves': ('movd-01', b'Legacy scalar/packed moves USIR PASS cases=8598\n'
                            b'Legacy scalar/packed moves AArch64 PASS cases=8598\n'),
    'x64-system-stack': ('tls-call-01', b'AMD64 TLS CALL rel32, 64-bit return, prefix bounds and precise restart: PASS (USIR)\n'
                         b'AMD64 TLS CALL rel32, 64-bit return, prefix bounds and precise restart: PASS (AArch64)\n'),
    'x64-sse-half-store': ('half-store-01', b'Legacy XMM half stores USIR PASS cases=4726\n'
                           b'Legacy XMM half stores AArch64 PASS cases=4726\n'),
}
G04 = 'ac424a745d3c9350aa7cdfc0ecddc7bfdcb963176ecb781e15d3e113a7752ba2'
G04_ARGV = 'a5f7e9604edf7da0337f592525be16b18132fe9eadecd13bb1beb95331a4241e'
G04_PINS = '0b28929d2b42f48b7715e0a04c919a0c3d594b0f683d5ba1ceb680f5d281a4a0'
G04_CLOSURE = '9dbb13b42ce4a52b0fe0d8a0c548510deedaee7245e50cc2c49a9527d0f39f4f'
G04_STAT = (251, 'bfd3096129edb6dcfd02145fd507a4b87d7373add3df0f9cb403ae4daba3529e')
G05_ARGV = 'ec91876e23a370b66005be5fea7220d4fe96453581faf50b279c12d752653f20'
OLD_RUNNER = '25eb13ebdb1fb9d1b8c5edf0354fa2d91f90280a6c13e079b2e5b877ec9e8353'
OLD_SOURCE = 'b07c558d088ac2936671c63c0e446a9848264996'
OLD_TREE = '124d4b2ffa04a6477a35fb72b3f13507f143be2a'
BOOT = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'
# G04-START-0108.md and post-run inspection 0058.
RUNNER, TICK, SUPERVISOR, MONITOR = 6359, 18172235, 5753, 6366
START, END = '2026-12-20T01:08:26Z', '2026-12-20T03:45:22Z'
TERMINAL = ('raw-status', 'end.utc', 'completion.json', 'serial.log', 'runner.log',
            'memory-samples.tsv')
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


def native13(raw, expected):
    """Validate a separately reviewed list of physical results and binary pins."""
    require(all((SOURCE, TREE, BUILDER)), 'unreviewed Native13 release')
    require(0 < len(raw) <= 8192, 'contract size')
    require(digest(raw) == hex_id(expected, 64), 'contract SHA-256 mismatch')
    data = json.loads(raw, object_pairs_hook=unique)
    keys(data, 'schema source tree builder libraries_unchanged runtime controls')
    require(data['schema'] == 'g05-native13-pins-v1' and data['libraries_unchanged'] is True,
            'require Native13 audit with unchanged shared libraries')
    for key in ('source', 'tree', 'builder'):
        hex_id(data[key], 40)
    runtime = file_pin(data['runtime'])
    require(data['source'] != OLD_SOURCE and data['tree'] != OLD_TREE
            and data['runtime']['sha256'] != OLD_RUNNER, 'stale Native12 build')
    require((data['source'], data['tree'], data['builder']) == (SOURCE, TREE, BUILDER),
            'wrong release')
    require(type(data['controls']) is list and len(data['controls']) == len(TESTS),
            'require three physical controls')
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
    require(set(binaries) == set(TESTS), 'missing physical control')
    hashes = [data['runtime']['sha256']] + [x['binary']['sha256'] for x in data['controls']]
    require(len(set(hashes)) == len(hashes) and OLD_RUNNER not in hashes and
            all(len(set(sha)) > 1 and sha != digest(b'') for sha in hashes),
            'duplicate, stale or invalid executable seal')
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


def read_prior(folder):
    def checked_json(name, expected):
        path = folder / name
        require(path.is_file() and not path.is_symlink() and path.stat().st_size <= 16384,
                'missing or oversized ' + name)
        raw = path.read_bytes()
        require(digest(raw) == expected, 'wrong ' + name)
        return json.loads(raw, object_pairs_hook=unique)

    old = checked_json('g04-native12-physical-pins.json', G04_PINS)
    require((old['source'], old['tree'], old['runtime']['sha256']) ==
            (OLD_SOURCE, OLD_TREE, OLD_RUNNER), 'G04 release')
    closure = checked_json('g04-closure.json', G04_CLOSURE)
    identity = dict(host_boot_id=BOOT, runner_pid=RUNNER, runner_starttime=TICK, start_utc=START)
    require(closure['identity'] == identity and closure['end_utc'] == END and
            closure['raw_status'] == 3, 'G04 identity')
    files = {**closure['terminal_receipts'], **closure['terminal_files']}
    require(set(files) == set(TERMINAL), 'G04 terminal inventory')
    return old, files


def prior_block(original, args, files):
    # The hashed runner-start.stat was identical in the before and after reads
    # of proof-20261220T034619.633214Z. A matching PID alone is insufficient.
    lines = [
        '    private_dir "$PRE"', '    ram_dir "$PRE"',
        '    [ "$(val "$PRE/host-boot-id")" = "$BOOT" ]',
        f'    [ "$(val "$PRE/start.utc")" = {START} ]',
        f'    [ "$(val "$PRE/end.utc")" = {END} ]',
        '    [ "$(val "$PRE/raw-status")" = 3 ]',
        f'    [ "$(val "$PRE/runner-pid")" = {RUNNER} ]',
        f'    [ "$(val "$PRE/supervisor-pid")" = {SUPERVISOR} ]',
        f'    [ "$(val "$PRE/launcher-pid")" = {SUPERVISOR} ]',
        f'    [ "$(val "$PRE/memory-observer.pid")" = {MONITOR} ]',
        f'    sealed "$PRE/runner-start.stat" {G04_STAT[0]} {G04_STAT[1]}',
        f'''    [ "$("$B" awk '{{print $1}}' "$PRE/runner-start.stat")" = {RUNNER} ]''',
        f'    [ "$(starttime "$PRE/runner-start.stat")" = {TICK} ]',
        f'    [ ! -e /proc/{RUNNER} ] && [ ! -e /proc/{SUPERVISOR} ] && [ ! -e /proc/{MONITOR} ]',
        '    [ ! -e "$PRE/raw-status.tmp" ] && [ ! -L "$PRE/raw-status.tmp" ]',
        f'    sealed "$PRE/launcher.sh" {len(original)} {G04}',
        f'    sealed "$PRE/argv.nul" {len(args)} {G04_ARGV}',
    ]
    for name in TERMINAL:
        item = files[name]
        size, sha = item['size'], item['sha256']
        lines.append(f'    sealed "$PRE/{name}" {size} {sha}')
    return ' &&\n'.join(lines) + '\n'


def generate(original, raw=None, expected=None, *, evidence=None):
    require(digest(original) == G04, 'unrecognized G04 launcher')
    old, files = read_prior(BASE.parent if evidence is None else evidence)
    script = original.decode('ascii')
    before = argv(script)
    require(digest(before) == G04_ARGV, 'unexpected G04 argv')
    if raw is None:
        require(expected is None, 'missing contract')
        data = dict(source='@SOURCE@', tree='@TREE@', builder='@BUILDER@',
                    runtime={'sha256': '@RUNTIME_SHA256@'})
        runtime = '@RUNTIME_BYTES@ @RUNTIME_SHA256@'
        controls = '    false && # @PHYSICAL_CONTROLS@'
        expected = '@CONTRACT_SHA256@'
        script = once(script, 'set -u\n', "echo 'G05_REFUSED unresolved_contract' >&2\nexit 2\nset -u\n")
    else:
        data, runtime, controls = native13(raw, expected)

    script = script.replace('G04', 'G05').replace('g04', 'g05')
    script = once(script, '# native12 binary', '# native13 binary')
    script = once(script, 'N=/run/p0/p1-native12-physical-01', 'N=/run/p0/p1-native13-physical-01')
    script = once(script, 'PRE=/run/p0/p1-stock-gpu-g03-01/sample-g03',
                  'PRE=/run/p0/p1-stock-gpu-g04-01/sample-g04')
    start = script.index('    private_dir "$PRE"')
    end = script.index('}\nidentity() {', start)
    script = script[:start] + prior_block(original, before, files) + script[end:]
    start = script.index('    private_dir "$N/movd-01"')
    end = script.index('\n    no_guest\n', start)
    script = script[:start] + controls + script[end:]
    script = once(script, f'sealed "$R" {file_pin(old["runtime"])}', f'sealed "$R" {runtime}')
    start = script.index("    printf 'source=")
    end = script.index('    snapshot "$S/admission"', start)
    contract = (fr"source={data['source']}\ntree={data['tree']}\nbuilder={data['builder']}\n"
                fr"runner_sha256={data['runtime']['sha256']}\ncontract_sha256={expected}\n"
                r"shared_libraries=native09_identical_native10_native11_native12_native13_sha256sums\n")
    script = script[:start] + f'    printf \'{contract}\' > "$S/build-contract" || die contract\n' + script[end:]
    args = argv(script)
    require(args == before.replace(b'/p1-native12-physical-01/', b'/p1-native13-physical-01/') and
            digest(args) == G05_ARGV, 'unexpected G05 argv')
    script = once(script, f'sealed "$S/argv.nul" {len(before)} {G04_ARGV}',
                  f'sealed "$S/argv.nul" {len(args)} {G05_ARGV}')
    require(all(x not in script for x in ('g03', 'G03', 'native12-physical-01', OLD_RUNNER,
            OLD_SOURCE, OLD_TREE, G04_PINS)), 'unresolved predecessor')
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
