#!/usr/bin/env python3
"""Private G12 observations. Read only the fixed HTTP endpoint and write local evidence."""
import argparse
from contextlib import contextmanager
import datetime as dt
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time
import types
import urllib.request

HERE = Path(__file__).resolve().parent
SESSION = 'observation-loop-01'
OLD = HERE.parent / 'g11-prepare' / SESSION
BASE_URL = 'http://172.31.0.2:26420'
BOOT = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'
G11 = {'contract_sha256': 'de94b1418773c68b05ce913cef20229ba86e6facdba50323c33ddd5796f037be', 'closure_sha256': '47a313c45b2ce77e9512d8c4874687c6637590fd9d25e4a6d0b6964a6199ddbb', 'stat_bytes': 252, 'identity_sha256': '5fc35e27029efc62a6eefac88af73a7e8bc4e1910e9b6b817bbe2b2133df531f', 'proof': 'proof-20261221T123932.630555Z', 'observed': '2026-12-21T12:39:32.630555+00:00', 'finished': '2026-12-21T12:39:33.559394+00:00', 'end': '2026-12-21T12:39:14Z', 'status': 3, 'snapshot': 'dc78869547d8aab1fe00a6628cb32180f4f19be7a396754e3f8773c9654074a2', 'requests': 'ce278418fc8a3c34c1034ef63d7548e6a41424c99e01a64610cfaa3913e08600', 'chain': '171bb6ab24ce8834275e171db87a23b30382258e910ce747d44f3439118fdd65', 'observations': 17, 'mode': {'kind': 'budget', 'status': 6, 'stop_sha256': '3479c1fc0e741e561321fd700252b69fa538a4fd524556b4b67e49a18e0479c3', 'retired': 12000000000, 'calls': 1561790, 'stop': 'guest instruction budget exhausted', 'rip': '000070efc516dd04', 'capture_outcome': 'request_without_resource', 'after_frame': 16066}, 'markers': {'raw-status': b'3\n', 'end.utc': b'2026-12-21T12:39:14Z\n', 'completion.json': b'{"schema":"p1-g11-completion-v1","runner_raw_status":3,"xorg_claimed":false,"kde_claimed":false,"panel_claimed":false}\n'}, 'files': {'memory-samples.tsv': {'sha256': 'c9ef67da5663859f098956e02948067a5f5ab1cd2709a81eced2ce26896f263c', 'size': 39805}, 'runner.log': {'sha256': '81e018a9d6fb7fc85cd3df58958af1cbc25dbcb7d4d913e9c625d329292d9cb6', 'size': 12512081}, 'serial.log': {'sha256': 'e77d27274edefbc2a46c123d24364db8c9de02a61ba2ce954df569d801cc8eac', 'size': 77615}, 'completion.json': {'sha256': '4e04282f7ba383db0c2c7f3b48ceb0056f50ef4c7c364755959c2120bb1b09b1', 'size': 119}, 'end.utc': {'sha256': 'f3af34620f665fa4b5fea486f938d930f20e2efbe06975c628b4c4c48f7a79e0', 'size': 21}, 'raw-status': {'sha256': '1121cfccd5913f0a63fec40a6ffd44ea64f9dc135c66634ba001d10bcf4302a2', 'size': 2}}, 'nonce': 'ba21abafcf9c488b9c9b3a4bbe0ebf1a'}
G11_STAT = '5d70580eeaa8084555e14efdab7f152268210246790762e5735d535c0ea1a28f'
G11_IDENTITY = dict(host_boot_id=BOOT, runner_pid=10716, runner_starttime=28750835, start_utc='2026-12-21T06:31:32Z')
G11_SERVER_TICK = 28777576
G11_END = G11['end']
G11_SNAPSHOT = G11['snapshot']
VIEW = b'native-presenter view=hoag-virtual-v1 virtual=1280x720 flip_y=1 filter=linear-full-nearest-crop'
OPEN = b'native-presenter open native=720x1280 guest=1280x720 rotation=0 vendor=NVIDIA Corporation renderer=NVIDIA Tegra X1 (rev B) (nvgpu)/integrated cpu_upload=0 readback=0'
PREVIOUS_PIDS = (5753, 6359, 6366, 17631, 19716, 20418, 20425, 20483, 24200, 24731, 24738,
                 31336, 32224, 32231, 32286, 13241, 14339, 14346, 14402, 458, 1787, 1794, 1849, 18722, 20305, 20312, 20368, 9027, 10716, 10723, 10824)
# Intent only. Verify each response against the separate guest-control evidence.
G12_NONCE = G11['nonce']
PLAN = {
    'sample': '/run/p0/p1-stock-gpu-g12-01/sample-g12', 'runtime': 'Native18',
    'runtime_path': '/run/p0/p1-native18-physical-01/linux_direct16',
    'argv_nul_bytes': 779,
    'argv_nul_sha256': 'e934119d1462ff0e4f7a541caae6317910136855302267ab070fb413770d3264',
    'hosted_layout': 'installed1280', 'installer_capable': False, 'cow': False,
    'ram_mib': 1280, 'instructions': 12000000000, 'calls': 1650000, 'disk': 'ro',
    'g02_initrd_sha256': '4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3',
}
INTERVAL, MAX_CALLS, WALL = 60, 405, 24300
G03_SHA = '1ff599261ea7808591095c64ed40d53ff5110b0f574891171e4d5a5041280f9b'
MODULES = {
    'observe_s34_http.py': '3b650637d067dd8368decd64138cc674b8adfdf6eff653cb0a4d0cca5424d6b6',
    's34_observation_loop.py': '56c915c3a0e80d0025f5b5dd1ef992c18d548a4eb29dba190b730d78049a3c28',
}
LOGS = {'serial.log': 1 << 20, 'runner.log': 16 << 20, 'memory-samples.tsv': 128 << 10}
TERMINAL = {'raw-status': 32, 'end.utc': 64, 'completion.json': 2048}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def local(path, limit=65536):
    require(not path.is_symlink() and path.is_file(), 'expected regular file ' + path.name)
    with path.open('rb') as stream:
        data = stream.read(limit + 1)
    require(len(data) <= limit, 'source exceeds bound')
    return data


def modules(root):
    # Execute only a digest-verified source buffer. Inherit the exact G03
    # loader, including the independent hashes on both S34 modules.
    path = root / 'g03_base.py'
    code = local(path)
    require(digest(code) == G03_SHA, 'G03 wrapper changed')
    base = types.ModuleType('g03_base')
    base.__file__ = str(path)
    exec(compile(code, str(path), 'exec'), base.__dict__)
    require(base.MODULES == MODULES and base.BOOT == BOOT, 'inherited module contract')
    reader, reader_data = base.module(base.READER, root)
    loop, loop_data = base.module(base.LOOP, root)
    loop.INTERVAL, loop.MAX_CALLS, loop.WALL = INTERVAL, MAX_CALLS, WALL
    reader.BASE_URL = BASE_URL
    return base, reader, loop, {'g03_base.py': code, base.READER: reader_data, base.LOOP: loop_data}


def utc_stamp(text):
    require(type(text) is str and re.fullmatch(r'[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z', text),
            'expected UTC with integral seconds')
    return dt.datetime.strptime(text, '%Y-%m-%dT%H:%M:%SZ')


def identity(raw, base):
    obj = json.loads(raw, object_pairs_hook=base.unique_pairs)
    require(type(obj) is dict and set(obj) == {
        'schema', 'host_boot_id', 'runner_pid', 'runner_starttime', 'start_utc'
    } and obj['schema'] == 'p1-g12-http-identity-v1', 'invalid G12 identity')
    del obj['schema']
    require(obj['host_boot_id'] == BOOT, 'Switch boot changed')
    pid, ticks = obj['runner_pid'], obj['runner_starttime']
    require(type(pid) is int and 2 <= pid < 4194304 and pid not in PREVIOUS_PIDS,
            'invalid G12 runner PID')
    require(type(ticks) is int and G11_SERVER_TICK < ticks < (1 << 63), 'invalid G12 start tick')
    require(utc_stamp(obj['start_utc']) > utc_stamp(G11_END),
            'G12 must follow G11 closure')
    return obj


def contract(raw, expected, wrapper):
    return {'schema': 'p1-g12-observation-loop-v1', 'observer_sha256': digest(wrapper),
            'expected_run': PLAN, 'g11_snapshot_sha256': G11_SNAPSHOT, 'g11_requests_sha256': G11['requests'],
            'g11_closure_sha256': G11['closure_sha256'], 'g11_contract_sha256': G11['contract_sha256'],
            'g11_chain_sha256': G11['chain'], 'g11_terminal_kind': G11['mode']['kind'],
            'g11_start_stat_sha256': G11_STAT, 'g11_closed_utc': G11_END,
            'g11_server_tick': G11_SERVER_TICK, 'expected_guest_nonce': G12_NONCE,
            'identity_sha256': digest(raw), 'identity': expected, 'module_sha256': MODULES,
            'g03_base_sha256': G03_SHA, 'base_url': BASE_URL, 'interval_seconds': INTERVAL,
            'max_observations': MAX_CALLS, 'wall_seconds': WALL, 'child_timeout_seconds': 65}


def same(a,b):
    return json.dumps(a,sort_keys=True)==json.dumps(b,sort_keys=True)


def predecessor(sources):
    proof = sources / G11['proof']
    require(sources.is_dir() and not sources.is_symlink() and proof.is_dir() and not proof.is_symlink(),
            'untrusted proof directory')
    return verify_prior(lambda name,bound:local(proof/name,bound))


def verify_prior(get):
    """Check all sealed final bytes again. No access to a predecessor endpoint."""
    data=get('snapshot.json',65536)
    require(digest(data)==G11['snapshot'] and digest(get('requests.json',65536))==G11['requests'],
            'terminal snapshot or requests changed')
    snap=json.loads(data)
    expected=dict(terminal_checkpoint=True,identity=G11_IDENTITY,identity_sha256=G11['identity_sha256'],
                  terminal_records=dict(raw_status=G11['status'],end_utc=G11['end'],both_observed=True),
                  base_url='http://172.31.0.2:26419',observed_utc=G11['observed'],
                  finished_utc=G11['finished'],snapshot_atomic=False,expected_boot_header=True,
                  process_liveness_claimed=False,physical_frame_claimed=False,files=G11['files'])
    require(same({k:snap.get(k) for k in expected},expected),'G11 owner, files or terminal state')
    for stage in ('before','after'):
        stat=get('runner-start.stat.'+stage,2048)
        require(len(stat)==G11['stat_bytes'] and digest(stat)==G11_STAT,'wrong G11 start record')
        for field,key in (('runner-pid','runner_pid'),('host-boot-id','host_boot_id'),('start.utc','start_utc')):
            require(get(field+'.'+stage,128)==(str(G11_IDENTITY[key])+'\n').encode(),'wrong G11 identity')
    for name,bound in {**LOGS,**TERMINAL}.items():
        raw=get(name,bound)
        require(G11['files'][name]==dict(size=len(raw),sha256=digest(raw)),'terminal file changed')
        if name in TERMINAL:
            require(raw==G11['markers'][name] and get(name+'.after',bound)==raw,'terminal marker changed')
        if name=='runner.log':
            require(header_matches(raw),'wrong G11 geometry or boot profile')
            check_stop(raw,G11['mode'],G11['status'])
            request = b'native-presenter capture=requested after_frame=16066'
            failed = b'native-presenter capture=failed stage=closed_without_resource code=125'
            events = re.findall(rb'(?m)^native-presenter capture=(?:requested|failed|complete)[^\n]*$',raw)
            require(G11['mode']['capture_outcome']=='request_without_resource' and events==[request,failed],
                    'wrong G11 capture outcome')
    return snap['files']


def check_stop(data,spec,status):
    """The shell receipt and a verified replay trailer have separate meanings."""
    trailer=re.search(rb'(?m)^native replay total syncs=[0-9]+\n\Z',data)
    if status!=3:
        require(spec=={'kind':'signal-compatible' if 129<=status<=192 else 'wrapper-only'}
                and (not trailer or status==2),'unverified replay trailer')
        return
    require(trailer,'missing replay trailer')
    stops=re.findall(rb'(?m)^stop=[^\n]*$',data)
    require(len(stops)==1 and digest(stops[0])==spec['stop_sha256'],'G11 stop changed')
    rip=spec['rip']
    require(re.fullmatch('stop='+re.escape(spec['stop'])+rf' rip={rip} retired={spec["retired"]} '
                         rf'opcode=[0-9a-f]{{1,8}} memory=[0-9a-f]{{16}} port=[0-9a-f]{{4}} calls={spec["calls"]}',
                         stops[0].decode('ascii')),'inconsistent G11 stop')
    markers=re.findall(rb'(?m)^guest-code-fingerprint [^\n]*$',data)
    if 'fingerprint' in spec:
        n=spec['length']
        require(markers==[(f'guest-code-fingerprint version=1 rip={rip} window=15 length={n} '
                           f'complete={int(n==15)} sha256={spec["fingerprint"]}').encode()],
                'wrong G11 guest fingerprint')
    else:
        require(not markers,'unexpected G11 guest fingerprint')
    expected=int(spec['status']==6 and spec['calls']==1650000 and spec['retired']<12000000000)
    require(data.count(b'\nrunner-call limit reached\n')==expected,'call-limit marker')


def prepare(root, config, sources):
    base, _, loop, files = modules(sources)
    raw = local(config, 4096)
    expected = identity(raw, base)
    require(root.name == SESSION and root == root.resolve(), 'unexpected observer directory')
    require(loop.CHILD_TIMEOUT == 65, 'unexpected child timeout')
    predecessor(sources)
    return raw, expected, loop, files


def reserve(root, config, wrapper, sources):
    """Reserve one canonical directory once, including after failure or terminal status."""
    raw, expected, loop, files = prepare(root, config, sources)
    root.mkdir(mode=0o700, exist_ok=False)
    for name, data in {**files, 'identity.json': raw, 'observer.py': wrapper}.items():
        loop.save(root / name, data)
    loop.status(root / 'launch.json', {**contract(raw, expected, wrapper), 'created_utc': loop.utc()})
    return loop, expected


def start(config):
    require(Path(__file__).name == 'observe_g12.py', 'start only from original entry point')
    root = HERE / SESSION
    loop, expected = reserve(root, config, local(Path(__file__)), OLD)
    args = [sys.executable, '-I', '-B', str(root / 'observer.py'), '_run']
    with (root / 'loop.stdout').open('xb') as out, (root / 'loop.stderr').open('xb') as err:
        child = subprocess.Popen(args, stdin=subprocess.DEVNULL, stdout=out, stderr=err,
                                 start_new_session=True, close_fds=True)
    receipt = {'pid': child.pid, 'output_root': str(root), 'command': args,
               'created_utc': loop.utc(), 'identity': expected}
    loop.status(root / 'spawn.json', receipt)
    return receipt


def owned(root):
    require(root.name == SESSION and root == root.resolve(), 'unowned output directory')
    base, reader, loop, _ = modules(root)
    raw = local(root / 'identity.json', 4096)
    expected = identity(raw, base)
    wrapper = local(root / 'observer.py')
    require(wrapper == local(Path(__file__)), 'observer source changed')
    launch = json.loads(local(root / 'launch.json'), object_pairs_hook=base.unique_pairs)
    launch.pop('created_utc')
    require(json.dumps(launch, sort_keys=True) == json.dumps(contract(raw, expected, wrapper), sort_keys=True),
            'changed observer contract')
    loop.OBSERVER_SHA = digest(wrapper)
    reader.IDENTITY = expected
    return reader, loop, digest(raw)


@contextmanager
def access(root, *, snapshot):
    # The periodic worker has priority. A competing manual request fails
    # immediately. The inherited loop bounds its child at 65 seconds.
    with (root / 'launch.json').open('rb') as stream:
        fcntl.flock(stream, fcntl.LOCK_EX | (fcntl.LOCK_NB if snapshot else 0))
        yield


def observe(root, reader, identity_sha, *, opener=None):
    result = reader.observe(root / 'observations', opener=opener)
    reader.save(Path(result['observation_dir']) / 'g12-contract.json', reader.encoded({
        'schema': 'p1-g12-http-observation-v1', 'base_url': BASE_URL,
        'identity': reader.IDENTITY, 'identity_sha256': identity_sha,
        'reader_sha256': MODULES['observe_s34_http.py'], 'physical_frame_claimed': False,
        'process_liveness_claimed': False}))
    return result


def terminal_records(reader, records):
    status = end = None
    if 'raw-status' in records:
        status = reader.decimal(reader.token(records['raw-status']), 'raw-status')
        require(status <= 255, 'invalid exit code')
    if 'end.utc' in records:
        end = reader.token(records['end.utc'])
        require(utc_stamp(end) >= utc_stamp(reader.IDENTITY['start_utc']), 'end precedes start')
    if 'completion.json' in records:
        def pairs(items):
            result = dict(items)
            require(len(result) == len(items), 'duplicate terminal key')
            return result
        data = json.loads(records['completion.json'], object_pairs_hook=pairs)
        claims = {'xorg_claimed', 'kde_claimed', 'panel_claimed'}
        require(type(data) is dict and set(data) == claims | {'schema', 'runner_raw_status'}
                and all(data[key] is False for key in claims) and data['schema'] == 'p1-g12-completion-v1'
                and type(data.get('runner_raw_status')) is int
                and data['runner_raw_status'] == status and end is not None, 'inconsistent completion')
    return {'raw_status': status, 'end_utc': end, 'both_observed': status is not None and end is not None}


def header_matches(data):
    """Check observable boot settings only. Runtime, path and initrd digest need launcher proof."""
    rows = data[:16384].splitlines()
    if any(row.startswith(b'profile=') for row in rows):
        return False
    views = [i for i,row in enumerate(rows) if row.startswith(b"native-presenter view=")]
    opens = [i for i,row in enumerate(rows) if row.startswith(b"native-presenter open ")]
    if len(views)!=1 or opens!=[views[0]+1] or rows[views[0]]!=VIEW or rows[opens[0]]!=OPEN:
        return False
    tests = {
        b'graphics-boot-budget ': rb'graphics-boot-budget retired-limit=12000000000 call-limit=1650000 requested=12000000000 max-calls=1650000',
        b'hosted-layout=': (rb'hosted-layout=installed1280 installer-capable=0 ram-mib=1280 '
                            rb'mapped=1342177280 e820-ram=1341784064 kernel=15128968 '
                            rb'initrd=9015808 initrd-at=4fb66000'),
        b'virtio-blk mode=': rb'virtio-blk mode=ro bytes=3221225472 virtio_mmio\.device=512@0xf0000000:5',
        b'virtio-blk backend=': rb'virtio-blk backend=zstd compressed-bytes=682305938 overlay-file-bytes=0 overlay-cap=0 metadata-workspace-bytes=2653264 original-sha256=32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202',
    }
    return all(len(matches := [row for row in rows if row.startswith(tag)]) == 1
               and re.fullmatch(pattern, matches[0]) is not None for tag, pattern in tests.items())


def snapshot(root, reader, identity_sha, *, opener=None):
    """One bounded private prefix. Nothing is sent to the serial interface."""
    stamp = dt.datetime.now(dt.timezone.utc)
    out = root / ('proof-' + stamp.strftime('%Y%m%dT%H%M%S.%fZ'))
    out.mkdir(mode=0o700, exist_ok=False)
    client = reader.Reader(out, opener or urllib.request.build_opener(
        urllib.request.ProxyHandler({}), reader.NoRedirect()))
    # Leave room for a scheduled 65-second child already waiting for our lock.
    client.deadline = min(client.deadline, time.monotonic() + 30)
    manifest = {'observed_utc': stamp.isoformat(), 'identity': reader.IDENTITY,
                'identity_sha256': identity_sha, 'base_url': BASE_URL,
                'snapshot_atomic': False, 'files': {}, 'physical_frame_claimed': False,
                'process_liveness_claimed': False}
    try:
        before = reader.identity(client, 'before')
        # A terminal checkpoint requires all three markers before log reads.
        # Newly appearing markers during collection belong to a later prefix.
        terminal = {}
        for name, limit in TERMINAL.items():
            buf, _ = client.fetch(name, limit, name, optional=True)
            if buf is not None:
                terminal[name] = buf
                manifest['files'][name] = {'sha256': digest(buf), 'size': len(buf)}
        manifest['terminal_records'] = terminal_records(reader, terminal)
        closed = len(terminal) == len(TERMINAL)
        for name, limit in LOGS.items():
            buf, rec = client.fetch(name, limit, name, kind='static' if closed else 'head')
            require(rec['head_length'] <= limit, 'whole prefix exceeds maximum for ' + name)
            manifest['files'][name] = {'sha256': digest(buf), 'size': len(buf)}
            if name == 'runner.log':
                manifest['expected_boot_header'] = header_matches(buf)
            if name == 'serial.log':
                manifest['prompt_suffix'] = buf.split(b'\n')[-1] in (
                    b'skrillex-stock-gpu# ', b'skrillex-stock-gpu# \x1b[6n')
                # Only record tag names. Verify full lines, nonces and prompt
                # freshness separately before making any operational decision.
                markers = re.findall(
                    rb'^(P1GPU-(?:OBSERVED|DRIVER-PASS|END)|G02_(?:GUEST_READINESS|XORG|STATUS|XMESSAGE)_[A-Z_]{1,32}'
                    rb'|(?:G0[3456789]|G10|G11|G12)_(?:CARD|XORG)_[A-Z_]{1,32})(?=[: =\r\n])[^\n]*\n', buf, re.M)
                manifest['serial_markers'] = [tag.decode('ascii') for tag in markers[-24:]]
        if closed:
            for name, limit in TERMINAL.items():
                buf, _ = client.fetch(name, limit, name + '.after')
                require(buf == terminal[name], 'terminal marker changed')
        require(reader.identity(client, 'after') == before, 'identity changed')
        manifest['terminal_checkpoint'] = closed
    finally:
        reader.save(out / 'requests.json', reader.encoded(client.requests))
    manifest['finished_utc'] = dt.datetime.now(dt.timezone.utc).isoformat()
    reader.save(out / 'snapshot.json', reader.encoded(manifest))
    return {'path': str(out), 'snapshot_sha256': digest(reader.encoded(manifest)), **manifest}


def worker(root, output):
    require(Path(__file__).name == 'observer.py' and output == root / 'observations',
            'periodic observation requires the owned loop')
    expected = str(os.getppid())
    owner = json.loads(local(root / 'owner.json'))
    require(local(root / 'run-once') == (expected + '\n').encode()
            and str(owner['pid']) == expected
            and owner['boot_id'] == Path('/proc/sys/kernel/random/boot_id').read_text().strip()
            and owner['starttime'] == Path('/proc', expected, 'stat').read_text().rsplit(') ', 1)[1].split()[19],
            'observation parent changed')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', nargs='?', default='_once', choices=('check', 'start', 'snapshot', '_run', '_once'))
    parser.add_argument('--identity-config', type=Path)
    parser.add_argument('--output-root', type=Path, help=argparse.SUPPRESS)
    args = parser.parse_args()
    os.umask(0o077)
    try:
        require((args.identity_config is not None) == (args.mode in ('check', 'start'))
                and (args.output_root is not None) == (args.mode == '_once'), 'invalid mode options')
        if args.mode == 'check':
            raw, _, _, _ = prepare(HERE / SESSION, args.identity_config, OLD)
            require(not (HERE / SESSION).exists(), 'observer directory already reserved')
            print(json.dumps({'local_check_only': True, 'identity_sha256': digest(raw),
                              'observer_sha256': digest(local(Path(__file__))), 'expected_run': PLAN}))
            return 0
        require('microsoft' in Path('/proc/sys/kernel/osrelease').read_text().lower(), 'requires WSL')
        if args.mode == 'start':
            result = start(args.identity_config)
        else:
            root = HERE / SESSION if args.mode == 'snapshot' else HERE
            reader, loop, seal = owned(root)
            if args.mode == '_run':
                require(Path(__file__).name == 'observer.py', 'owned loop required')
                return loop.run(root, root / 'observer.py')
            if args.mode == '_once':
                worker(root, args.output_root)
                with access(root, snapshot=False):
                    result = observe(root, reader, seal)
            else:
                require((root / 'run-once').is_file(), 'missing observer owner')
                with access(root, snapshot=True):
                    result = snapshot(root, reader, seal)
        print(json.dumps(result, separators=(',', ':')))
        return 0 if result.get('validated', True) else 2
    except Exception as exc:
        print(json.dumps({'validated': False, 'error': type(exc).__name__ + ': ' + str(exc)[:512]}))
        return 2


if __name__ == '__main__':
    raise SystemExit(main())
