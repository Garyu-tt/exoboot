#!/usr/bin/env python3
"""Generate LF bytes offline. The default preview exits before any device checks."""
import argparse
from datetime import datetime
import hashlib
import json
from pathlib import Path
import re
import shlex
from string import Template
import sys

HERE = Path(__file__).resolve().parent
BASE = HERE.parents[1] / 'exoboot/docs/evidence/p1-g08-native16-physical-20261220/launch_stock_gpu_g08.sh'
if (HERE.parent/'p1-g08-native16-physical-20261220').is_dir():
    BASE = HERE.parent/'p1-g08-native16-physical-20261220/launch_stock_gpu_g08.sh'
# Set only from an independently checked Native17 build and physical receipts.
SOURCE = None
TREE = None
BUILDER = None
RUNTIME_SHA256 = None
RUNTIME_BYTES = None
PHYSICAL_SHA256 = None
# Expected outputs only. Every receipt and executable needs a new Native17 seal.
TESTS = {
    'x64-sse-scalar-moves': ('movd-01', b'Legacy scalar/packed moves USIR PASS cases=8598\n'
                            b'Legacy scalar/packed moves AArch64 PASS cases=8598\n'),
    'x64-system-stack': ('tls-call-01', b'AMD64 TLS CALL rel32, 64-bit return, prefix bounds and precise restart: PASS (USIR)\n'
                         b'AMD64 TLS CALL rel32, 64-bit return, prefix bounds and precise restart: PASS (AArch64)\n'),
    'x64-sse-half-store': ('half-store-01', b'Legacy XMM half stores USIR PASS cases=4726\n'
                           b'Legacy XMM half stores AArch64 PASS cases=4726\n'),
    'x64-sse-movups': ('movups-01', b'Legacy MOVUPS USIR PASS cases=5676\n'
                       b'Legacy MOVUPS AArch64 PASS cases=5676\n'),
    'x64_movlhps_regression': ('movlhps-01', b'Legacy MOVLHPS USIR PASS cases=8193\n'
                               b'Legacy MOVLHPS AArch64 PASS cases=8193\n'),
    'x64_rotate_byte_regression': ('rotate-byte-01', b'Byte rotate USIR PASS cases=9312\n'
                                   b'Byte rotate AArch64 PASS cases=9312\n'),
}
G08 = '266e9e30b31a1b08133f851a7c0ecb68524bb52809ac1a9826800e86e76a764a'
G08_ARGV = '0878ff285250143f465b0769c119f86311529b3f861525aa93f35ded00e7b2a8'
G09_ARGV = 'bac97dca6cb8c794d19de614dfc645162689d93c29bb37a74ef52d188b313d93'
G08_PINS = '27a0dccdf66db20deb7195400f5a52a237dfb059f28dff96c6a2aa6d2ff8a63d'
G08_CLOSURE = 'eebd5b6c9db4eeba084c35efc8082ebbe54bc20a27f7de98e08b42230aadb9bb'
G08_PROOF = 'e41d5c93b6088d584c81823519782626a4fcf53470979381a42caa14107afc16'
G08_STAT = '1b0b2e9742104bf16596572bcd32984ffa11d139cc0e96e60da0e52a4440b6b3'
G08_CODE = 'af19206f6c0247da3872f1d98d9516a3ffd44628a28b50ff80ebf252c954ec7c'
BOOT = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'
RUNNER, TICK, SUPERVISOR, MONITOR = 14339, 23058555, 13241, 14346
SERVER, SERVER_TICK = 14402, 23062311
START, END = '2026-12-20T14:42:49Z', '2026-12-20T18:49:37Z'
TERMINAL = ('raw-status', 'end.utc', 'completion.json', 'serial.log', 'runner.log',
            'memory-samples.tsv')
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


def native17(raw, expected, old):
    """All six records must be from new runs, even if a binary is unchanged."""
    require(all((SOURCE, TREE, BUILDER, RUNTIME_SHA256, RUNTIME_BYTES, PHYSICAL_SHA256)),
            'unreviewed Native17 release')
    require(0 < len(raw) <= 8192 and digest(raw) == hex_id(expected, 64) == PHYSICAL_SHA256,
            'physical contract size or seal')
    data = json.loads(raw.decode('ascii'), object_pairs_hook=unique)
    keys(data, 'schema source tree builder libraries_unchanged runtime controls')
    require(data['schema'] == 'g09-native17-pins-v1' and data['libraries_unchanged'] is True,
            'Native17 with unchanged shared libraries required')
    release = tuple(hex_id(data[k], 40) for k in ('source','tree','builder'))
    require(release == (SOURCE, TREE, BUILDER) and SOURCE != old['source'] and TREE != old['tree'],
            'stale or different release')
    runtime = file_pin(data['runtime'])
    require(data['runtime'] == dict(bytes=RUNTIME_BYTES, sha256=RUNTIME_SHA256),
            'wrong Native17 runtime')
    prior = {item['binary']['sha256']: item for item in old['controls']}
    stale = {old['runtime']['sha256'],
             '507489d03991c78d26452307e45125c7698c2d9495db49ffce10e453e20383f9',
             'ca2745b1bc8d5ed2547d7debea482cfcaa58040c14c1386a5e1b752652b9d1b5',
             '1d906174bac7042dd616eb97834154f24b29b6a5564f5a307e214c81fab90cde',
             '25eb13ebdb1fb9d1b8c5edf0354fa2d91f90280a6c13e079b2e5b877ec9e8353',
             '998ab0ae0b6114ffab5d679d74b130df420ebb5697c20d87a19a94f915198ab5', digest(b'')}
    require(RUNTIME_SHA256 not in stale | set(prior) and len(set(RUNTIME_SHA256)) > 1, 'stale runtime')
    tests = TESTS
    require(type(data['controls']) is list and len(data['controls']) == len(tests) == 6,
            'require six new controls')
    paths, hashes, names, lines = set(), {RUNTIME_SHA256}, set(), []
    success = digest(b'0\n')
    for expected_name, item in zip(tests, data['controls'], strict=True):
        keys(item, 'name binary run status stdout stderr')
        name, run = leaf(item['name']), leaf(item['run'])
        require(name == expected_name and run == tests[name][0] and name != run and
                not paths.intersection((name,run)), 'control label or collision')
        paths.update((name,run))
        names.add(name)
        pin = file_pin(item['binary'])
        h = item['binary']['sha256']
        require(h not in stale | hashes and len(set(h)) > 1, 'duplicate or stale binary')
        require(h not in prior or (name == prior[h]['name'] and item['binary'] == prior[h]['binary']),
                'different prior executable')
        hashes.add(h)
        out = tests[name][1]
        for field, value in (('stdout', out), ('stderr', b'')):
            keys(item[field], 'bytes sha256')
            require(type(item[field]['bytes']) is int and
                    item[field] == dict(bytes=len(value),sha256=digest(value)), 'wrong control '+field)
        require(type(item['status']) is int and item['status'] == 0, 'nonzero control status')
        lines += [
            f'    private_dir "$N/{run}" &&',
            f'    sealed "$N/{name}" {pin} && [ -x "$N/{name}" ] &&',
            f'    sealed "$N/{run}/run.status" 2 {success} &&',
            f'    sealed "$N/{run}/run.stdout" {file_pin(item["stdout"])} &&',
            f'    sealed "$N/{run}/run.stderr" 0 {digest(b"")} &&',
        ]
    require(names == set(tests), 'missing control')
    return data, runtime, '\n'.join(lines), list(tests)


def predecessor(original, old, summary):
    require(old['schema'] == 'g08-native16-pins-v1' and
            summary['schema'] == 'p1-g08-closure-v1' and
            summary['terminal_checkpoint'] is True and summary['terminal_records_reread'] == 3 and
            summary['terminal_snapshot_sha256'] == G08_PROOF and
            summary['start_utc'] == START and summary['end_utc'] == END and summary['raw_status'] == 3 and
            summary['runner']['stop'] == 'unsupported guest instruction' and
            summary['runner']['status'] == 5 and summary['runner']['disk_bytes_written'] == 0 and
            summary['serial']['completed_status_responses'] == 6 and
            summary['authenticated_client_verified'] is True and summary['xorg_ready_verified'] is True and
            summary['runner']['fingerprint_sha256'] == G08_CODE and
            set(summary['terminal_receipts']) == set(TERMINAL[:3]) and
            set(summary['terminal_files']) == set(TERMINAL[3:]), 'wrong G08 closure')
    prior = original.split(b"    printf 'source=")[1].split(b"' >")[0]
    contract = b'source=' + prior.replace(b'\\n', b'\n')
    files = {'launcher.sh':dict(size=len(original), sha256=G08),
             'argv.nul':dict(size=773, sha256=G08_ARGV),
             'runner-start.stat':dict(size=258, sha256=G08_STAT),
             **summary['terminal_receipts'], **summary['terminal_files']}
    for name,value in [('host-boot-id',BOOT),('start.utc',START),('runner-pid',RUNNER),
                       ('launcher-pid',SUPERVISOR),('supervisor-pid',SUPERVISOR),
                       ('memory-observer.pid',MONITOR),('launcher.sha256',G08)]:
        buf = f'{value}\n'.encode()
        files[name] = dict(size=len(buf), sha256=digest(buf))
    files['build-contract'] = dict(size=len(contract),sha256=digest(contract))
    lines = ['    private_dir "$LAST8" && ram_dir "$LAST8"',
             '    private_dir "$N16" && ram_dir "$N16"',
             f'    sealed "$N16/linux_direct16" {file_pin(old["runtime"])}',
             '    [ ! -e "$LAST8/raw-status.tmp" ] && [ ! -L "$LAST8/raw-status.tmp" ]']
    lines += [f'    [ ! -e /proc/{pid} ]' for pid in (RUNNER,SUPERVISOR,MONITOR)]
    lines += [f'    sealed "$LAST8/{name}" {r["size"]} {r["sha256"]}' for name,r in files.items()]
    lines += [f'    [ "$(starttime "$LAST8/runner-start.stat")" = {TICK} ]',
              f'    [ "$("$B" awk \'{{print $1, $4}}\' "$LAST8/runner-start.stat")" = "{RUNNER} {SUPERVISOR}" ]']
    return 'closed_g08() {\n' + ' &&\n'.join(lines) + '\n}\n'


def generate(original, raw=None, expected=None, *, evidence=None):
    require(digest(original) == G08, 'unrecognized G08 launcher')
    old = checked_json((evidence or BASE.parent)/'g08-native16-physical-pins.json', G08_PINS)
    summary = checked_json((evidence or BASE.parent)/'g08-closure.json', G08_CLOSURE)
    before = argv(original.decode('ascii'))
    require(len(before) == 773 and digest(before) == G08_ARGV, 'unexpected G08 argv')
    script = original.decode('ascii').replace('G08', 'G09').replace('g08', 'g09')
    script = once(script, '# native16 binary', '# native17 binary')
    script = once(script, '\nN=/run/p0/p1-native16-physical-01\n',
                  '\nLAST8=/run/p0/p1-stock-gpu-g08-01/sample-g08\n'
                  'N16=/run/p0/p1-native16-physical-01\nN=/run/p0/p1-native17-physical-01\n')
    script = once(script, 'identity() {', predecessor(original, old, summary)+'identity() {')
    script = once(script, 'previous && refused_g05 && closed_g06 && closed_g07 &&',
                  'previous && refused_g05 && closed_g06 && closed_g07 && closed_g08 &&')
    # Preserve the five historical checks in their original Native16 directory.
    pos = script.index('    private_dir "$N/movd-01" &&')
    end = script.index('    no_guest\n', pos)
    prior = script[pos:end]
    require(prior.count('private_dir "$N/') == 5 and prior.count('sealed "$N/') == 20,
            'unexpected Native16 receipt block')
    script = script[:pos] + prior.replace('$N/', '$N16/') + script[end:]
    if raw is None:
        require(expected is None, 'missing contract')
        data = dict(source='@SOURCE@', tree='@TREE@', builder='@BUILDER@',
                    runtime={'sha256':'@RUNTIME_SHA256@'})
        runtime = '@RUNTIME_BYTES@ @RUNTIME_SHA256@'
        controls = '    false && # @PHYSICAL_CONTROLS@'
        names = list(TESTS)
        expected = '@CONTRACT_SHA256@'
        script = once(script, 'set -u\n', "echo 'G09_REFUSED unresolved_contract' >&2\nexit 2\nset -u\n")
    else:
        data, runtime, controls, names = native17(raw, expected, old)
    # Keep Native13, Native15 and Native16 receipts. All six new controls live under N.
    script = once(script, '    no_guest\n', controls+'\n    no_guest\n')
    script = once(script, f'sealed "$R" {file_pin(old["runtime"])}', f'sealed "$R" {runtime}')
    start = script.index("    printf 'source=")
    end = script.index('    snapshot "$S/admission"', start)
    contract = (fr"source={data['source']}\ntree={data['tree']}\nbuilder={data['builder']}\n"
                fr"runner_sha256={data['runtime']['sha256']}\ncontract_sha256={expected}\n"
                r"shared_libraries=native09_identical_native10_native11_native12_native13_native14_native15_native16_native17_sha256sums\n")
    contract += ''.join(fr"control_{name}=native17\n" for name in names)
    script = script[:start] + f'    printf \'{contract}\' > "$S/build-contract" || die contract\n' + script[end:]
    args = argv(script)
    require(args == before.replace(b'/p1-native16-physical-01/',b'/p1-native17-physical-01/') and
            len(args) == 773 and digest(args) == G09_ARGV, 'unexpected G09 argv')
    script = once(script, f'sealed "$S/argv.nul" 773 {G08_ARGV}', f'sealed "$S/argv.nul" 773 {G09_ARGV}')
    require(f'required={REQUIRED_MIB}*1024' in script and
            all(token not in script for token in ('--disk-cow','--profile16','--net-user')),
            'unexpected profile')
    # Protect the complete chain and all historical receipts when adding the new gate.
    previous = original.decode('ascii')
    guards = previous[previous.index('previous() {'):previous.index('identity() {')]
    archived = previous[previous.index('    private_dir "$U/movd-01"'):previous.index('    no_guest\n')]
    require(guards in script and archived.replace('$N/', '$N16/') in script,
            'historical closure or physical receipts changed')
    return script.encode('ascii')


def observer_identity(binding, launch):
    """Project a verified ten-field G09 binding into the private reader's schema."""
    keys(binding,'runner_pid runner_starttime start_utc host_boot_id server_pid server_starttime '
         'http_port native17_sha256 argv_nul_sha256 launcher_sha256')
    require(RUNTIME_SHA256 and PHYSICAL_SHA256 and b'unresolved_contract' not in launch and
            binding['native17_sha256'] == RUNTIME_SHA256 and binding['launcher_sha256'] == digest(launch)
            and binding['argv_nul_sha256'] == G09_ARGV, 'wrong launch binding')
    require(binding['host_boot_id'] == BOOT and type(binding['http_port']) is int
            and binding['http_port'] == 26417, 'boot or port')
    prior = {5753,6359,6366,17631,19716,20418,20425,20483,24200,24731,24738,
             31336,32224,32231,32286,RUNNER,SUPERVISOR,MONITOR,SERVER}
    for role in ('runner','server'):
        pid, tick = binding[role+'_pid'], binding[role+'_starttime']
        require(type(pid) is int and 2 <= pid < 4194304 and pid not in prior and
                type(tick) is int and SERVER_TICK < tick < 1<<63, 'stale '+role)
    require(binding['runner_pid'] != binding['server_pid'] and
            binding['runner_starttime'] <= binding['server_starttime'], 'server identity')
    stamp = binding['start_utc']
    fmt = '%Y-%m-%dT%H:%M:%SZ'
    require(type(stamp) is str and re.fullmatch(r'[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z',stamp) and
            datetime.strptime(stamp,fmt) > datetime.strptime(END,fmt), 'stale start')
    fields = ('runner_pid','runner_starttime','start_utc','host_boot_id')
    identity = {'schema':'p1-g09-http-identity-v1', **{k:binding[k] for k in fields}}
    return (json.dumps(identity,indent=2,sort_keys=True)+'\n').encode('ascii')


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--base', type=Path, default=BASE)
    parser.add_argument('--contract', type=Path)
    parser.add_argument('--contract-sha256')
    parser.add_argument('--observer-binding', type=Path)
    parser.add_argument('--observer-binding-sha256')
    args = parser.parse_args()
    require(args.base.is_file() and not args.base.is_symlink() and args.base.stat().st_size==24455,
            'expected G08 launcher')
    require((args.observer_binding is None) == (args.observer_binding_sha256 is None),
            'binding and digest required together')
    if args.contract is not None:
        require(args.contract.is_file() and not args.contract.is_symlink() and
                0 < args.contract.stat().st_size <= 8192, 'bounded contract file')
    pins = None if args.contract is None else args.contract.read_bytes()
    result = generate(args.base.read_bytes(), pins, args.contract_sha256, evidence=args.base.parent)
    print(f'bytes={len(result)} sha256={digest(result)} '
          f'argv_sha256={digest(argv(result.decode("ascii")))} preview={pins is None}', file=sys.stderr)
    if args.observer_binding is not None:
        require(pins is not None, 'release pins required for binding')
        binding = checked_json(args.observer_binding, args.observer_binding_sha256)
        result = observer_identity(binding, result)
        print(f'identity_sha256={digest(result)}', file=sys.stderr)
    sys.stdout.buffer.write(result)


if __name__ == '__main__':
    main()
