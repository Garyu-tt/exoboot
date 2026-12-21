#!/usr/bin/env python3
"""Verify the sealed G04 closure from local files. Output metadata only."""
import argparse
from datetime import datetime
import hashlib
import json
from pathlib import Path
import re
import sys

import verify_g04_prefix as boot
import verify_g04_readiness as ready
import verify_g04_xorg as xorg
from verify_g04_prefix import check, digest, read

sys.path.insert(0, str(Path(__file__).resolve().parent.parent/'p1-guest-3d-interval-20261220'))
import check_submits as stats

FIRST = 'proof-20261220T010941.254832Z'
LAST = 'proof-20261220T034619.633214Z'
CHAIN = 'd2da12c2b8f7c4fc7b1f885a1bb97c6ce28510700ee4eb933711f18dbb409ab4'
START_STAT = 'bfd3096129edb6dcfd02145fd507a4b87d7373add3df0f9cb403ae4daba3529e'
END = '2026-12-20T03:45:22Z'
RIP = '00007a22bce1a990'
CODE = '1212c1a720fc14bb521b66eaf0644b2f206c3983cf1c2961753e229880545143'
FINAL = {
    'serial.log': (71869, '05a2f3cefc594d7891c8403c725e53bda207b5daf2406469ed7347034a31728c'),
    'runner.log': (4299540, '0f979b36d8c38aeac9a20c76cff81c84022e64b8ef06cc1f9a81f901cb65dba7'),
    'memory-samples.tsv': (16703, 'd850797b43c82181067dd5628e0915295d8a3a020943f3e08cf922aebcc2d7a0'),
}
TERMINAL = {'raw-status':b'3\n', 'end.utc':(END+'\n').encode(),
            'completion.json':(b'{"schema":"p1-g04-completion-v1","runner_raw_status":3,'
                               b'"xorg_claimed":false,"kde_claimed":false,"panel_claimed":false}\n')}
IDENTITY = dict(runner_pid=boot.RUNNER, runner_starttime=boot.TICK,
                host_boot_id=boot.BOOT, start_utc=boot.START)
OWNER = {'runner-pid':5, 'runner-start.stat':251, 'start.utc':21, 'host-boot-id':37}
PENDING = '69b8146ac13a3105a8cb6a97bf4ffe86ad3eb401764a87c9761169e5173e3b2f'
DRM = (b'[  606.165502] [drm:virtio_gpu_dequeue_ctrl_func [virtio_gpu]] '
       b'*ERROR* response 0x1205 (command 0x109)\r\n')
HEADER = '714117e524a91891988aaf88f521cd14dabfce981e26e5dd2f8031e978dcfa66'


def serial(data):
    before = data[:71765]
    check(digest(before) == PENDING and xorg.transcript(before, 'pending') == 1, 'status boundary')
    check(data[71765:] == DRM, 'unexpected final DRM record')
    return dict(pending_status_prefix_sha256=PENDING, status_responses=1, ready_marker=False,
                final_record_sha256=digest(DRM), drm_response='0x1205', drm_command='0x109',
                drm_command_name='GET_CAPSET', drm_error_causality_established=False)


def memory(data):
    rows = data.split(b'\n')
    check(rows[0] == b'uptime pid starttime MemFree_KiB CmaFree_KiB VmRSS_KiB VmHWM_KiB'
          and not rows[-1] and len(rows) == 316, 'memory sample boundaries')
    last = high = 0
    low = 1 << 32
    for row in rows[1:-1]:
        check(re.fullmatch(rb'\d+\.\d\d(?: \d+){6}', row), 'memory sample format')
        t, *values = row.split()
        when = int(t.replace(b'.', b''))
        pid, tick, free, cma, rss, hwm = map(int, values)
        check((pid, tick) == (boot.RUNNER, boot.TICK) and
              (when - last in (3000, 3001) if last else when == tick), 'sample owner or cadence')
        check(free >= cma and hwm >= high and hwm >= rss > 0, 'memory counters')
        last, high, low = when, hwm, min(low, free-cma)
    return dict(samples=len(rows)-2, sampled_max_VmHWM_KiB=high, sampled_min_MemFree_minus_CmaFree_KiB=low)


def sample(rt, fx, old, progress, syncs):
    r = stats.fields(rt, 'runtime-stats', stats.RUNTIME)
    f = stats.fields(fx, 'fixed-cache-stats', stats.KEYS + stats.FIXED + ['overflow'])
    final = progress is None
    check(r['final'] == int(final) and all(f[k] == r[k] for k in ('final','retired','calls'))
          and f['version'] == 2 and f['overflow'] == r['counter-overflow'] == r['accounting-fault'] == 0
          and r['clock-valid'] == 1 and r['results'] == r['calls'], 'statistics join or accounting')
    cur = {**r, **{k:f[k] for k in stats.FIXED}}
    d = stats.delta(cur, old, ['elapsed-ns','retired','calls','native-blocks','cache-hits']+stats.FIXED)
    stats.fixed(d)
    check(d['elapsed-ns'] and 0 < d['retired'] <= stats.SLICE*d['calls'] and
          r['retired'] < 12000000000 and r['calls'] < 1650000 and
          f['emit_success']//10000 == syncs//10000, 'statistics bounds')
    if final:
        check(d['retired'] < 8000000 and (r['status'], r['rip'], r['retired'], r['calls']) ==
              (5, RIP, 5379814652, 667486), 'final runtime')
    else:
        p = stats.fields(progress, 'progress', stats.PROGRESS)
        check(p.items() <= r.items() and r['status'] in (6,12) and
              8000000 <= d['retired'] < 8000000 + stats.SLICE, 'progress gap or mismatch')
    return cur


def terminal(rows, cur):
    check(len(rows) == 10, 'extra terminal record')
    check(rows[0] == f'stop=unsupported guest instruction rip={RIP} retired=5379814652 '
          'opcode=f memory=00006235f1ba66e8 port=0000 calls=667486', 'stop record')
    check(rows[1] == f'guest-code-fingerprint version=1 rip={RIP} window=15 length=15 complete=1 sha256={CODE}',
          'code fingerprint')
    check(rows[2] == 'hlt pending-wakes=366 pit-wakes=2015 rtc-wakes=0 idle-ticks=54800092', 'halt counters')
    check(rows[3] == ('native-presenter frame=1632 producer=1632 consumer=1632 resource=0 cursor=0 readback=0 '
          'kind=clear cause=reset resource_frames=1629 cursor_frames=0 clear_frames=3')
          and stats.CONTEXT.fullmatch(rows[4]), 'last reset')
    check(rows[5].startswith('gpu-virgl close-ok='), 'missing GPU close')
    gpu = stats.fields(rows[5], 'gpu-virgl', ('close-ok contexts-created contexts-destroyed fences commands '
          'rejected backend-failures fence-waits polls copied-from-guest copied-to-guest').split())
    check(tuple(gpu.values()) == (1,6,6,3268,3272,1,0,3268,669867,12043497472,12043497472), 'GPU counters')
    check(rows[6] == 'native-presenter capture=failed stage=closed_without_resource code=125' and
          rows[7] == 'native-presenter close frames=1632 success=1 resource_frames=1629 cursor_frames=0 clear_frames=3',
          'presenter closure')
    check(rows[8] == 'virtio-blk read=84005888 written=0 guest-flushes=0' and
          rows[9] == f'native replay total syncs={cur["emit_success"]}' and cur['emit_success']==923070272,
          'storage or final synchronization count')
    return gpu


def runner(data):
    check(data.endswith(b'\n') and b'\r' not in data, 'truncated runner')
    rows = data[:-1].decode('ascii').split('\n')
    check(digest(('\n'.join(rows[:27])+'\n').encode()) == HEADER, 'changed startup')
    stats.startup(rows[1:26], boot.RUNNER, (8000000,12000000000,1650000,False,False,[]))
    i = 27
    syncs = progress = frames = resources = contexts = imports = 0
    cur = {}
    while i < len(rows) and not rows[i].startswith('runtime-stats '):
        line = rows[i]
        i += 1
        if line.startswith('native syncs='):
            syncs += 10000
            match = re.fullmatch(r'native syncs=([1-9][0-9]*) last_size=[1-9][0-9]*', line)
            check(match and int(match[1]) == syncs, 'sync gap')
        elif line.startswith('progress '):
            cur = sample(rows[i], rows[i+1], cur, line, syncs)
            progress += 1
            i += 2
        elif stats.CONTEXT.fullmatch(line):
            contexts += 1
        elif line == 'native-presenter import resource=2 texture=1 size=1280x720 format=2 flags=1':
            check(not imports and frames==2, 'import order')
            imports += 1
        elif line.startswith('native-presenter frame='):
            frames += 1
            cause = {1:'reset',2:'disable',3:'scanout',5:'scanout'}.get(frames,'flush')
            resource = frames > 2
            check(not resource or imports == 1, 'resource before import')
            resources += int(resource)
            kind = 'resource' if resource else 'clear'
            check(line == f'native-presenter frame={frames} producer={frames} consumer={frames} '
                  f'resource={2 if resource else 0} cursor=0 readback=0 kind={kind} cause={cause} '
                  f'resource_frames={resources} cursor_frames=0 clear_frames={frames-resources}', 'frame counters')
        else:
            raise ValueError('unsupported event')
    check((progress, frames, resources, imports, contexts, syncs) == (672,1631,1629,1,3,923070000)
          and len(rows) - i == 12, 'runner coverage')
    final = sample(rows[i], rows[i+1], cur, None, syncs)
    gpu = terminal(rows[i+2:], final)
    runtime = {k:final[k] for k in ('status','retired','calls','elapsed-ns','native-blocks','cache-hits')}
    return dict(progress_samples=progress, paired_runtime_and_fixed_samples=progress+1,
                stop='unsupported-guest-instruction', rip=RIP, fingerprint_bytes=15, fingerprint_sha256=CODE,
                final_runtime=runtime, final_fixed={k:final[k] for k in stats.FIXED}, gpu_close=gpu,
                swaps=frames+1, resource_frames=resources, cursor_frames=0, clear_frames=3, readbacks=0,
                capture_stage='closed_without_resource', capture_code=125, capture_request_logged=False,
                disk_bytes_read=84005888, disk_bytes_written=0, guest_flushes=0)


def exchanges(reqs, sizes, done, start, finish):
    """The range may end before a growing file's newer size in the GET header."""
    expected = []
    def add(name, size):
        expected.append((name, 'HEAD', 200 if size else 404, None, size))
        if size:
            expected.append((name, 'GET', 206, [0,size-1], size))
    for k,v in OWNER.items():
        add(k,v)
    for k,v in TERMINAL.items():
        add(k,len(v) if done else 0)
    for k in FINAL:
        add(k,sizes[k])
    if done:
        for k,v in TERMINAL.items():
            add(k,len(v))
    for k,v in OWNER.items():
        add(k,v)
    check(len(reqs) == len(expected), 'exchange count')
    grew = 0
    when = start
    for r,(name,method,status,rng,length) in zip(reqs,expected):
        check((r['name'],r['method'],r['status'],r['requested_range']) == (name,method,status,rng),
              'exchange order')
        current = r['requested_utc']
        check(when <= current <= finish, 'request timestamp')
        when = current
        headers = stats.unique(r['headers'])
        if status != 404:
            check(headers['Content-Length'] == str(length), 'content length')
        if rng:
            match = re.fullmatch(r'bytes 0-(\d+)/(\d+)', headers['Content-Range'])
            check(match and int(match[1]) == length-1 and int(match[2]) >= length, 'range mismatch')
            if int(match[2]) > length:
                check(name in FINAL and not done and int(match[2]) <= FINAL[name][0], 'unexpected growth')
                grew += 1
    return grew


def owner(folder, when):
    for name,value in [('host-boot-id',boot.BOOT),('runner-pid',str(boot.RUNNER)),('start.utc',boot.START)]:
        check(read(folder/(name+when),128) == (value+'\n').encode(), 'runner identity')
    raw = read(folder/('runner-start.stat'+when),2048)
    check(digest(raw) == START_STAT, 'different start record')
    f = raw.rsplit(b') ',1)[1].split()
    check(int(raw.split()[0]) == boot.RUNNER and int(f[1]) == boot.SUPERVISOR and int(f[19]) == boot.TICK,
          'different runner')


def checkpoint(folder, finals, previous, chain):
    done = folder.name == LAST
    expected = {'snapshot.json','requests.json',*FINAL}
    for ending in ('.before','.after'):
        expected.update(k+ending for k in OWNER)
    if done:
        expected.update(TERMINAL)
        expected.update(k+'.after' for k in TERMINAL)
    check(folder.is_dir() and not folder.is_symlink() and {f.name for f in folder.iterdir()} == expected,
          'changed checkpoint inventory')
    meta = read(folder/'snapshot.json', 65536)
    req = read(folder/'requests.json', 65536)
    chain.update(folder.name.encode('ascii') + hashlib.sha256(meta).digest() + hashlib.sha256(req).digest())
    m = stats.parse(meta)
    start, finish = m['observed_utc'], m['finished_utc']
    check(datetime.fromisoformat(start).strftime('proof-%Y%m%dT%H%M%S.%fZ') == folder.name
          and previous.get('finish','') < start < finish, 'checkpoint order')
    check(m['identity'] == IDENTITY and
          m['identity_sha256'] == 'd8ab548d613464146fa1343f28ecc2206ec6a5c67ea3b744853202652561be09' and
          m['base_url'] == 'http://172.31.0.2:26412' and m['snapshot_atomic'] is False
          and m['process_liveness_claimed'] is False and m['physical_frame_claimed'] is False,
          'snapshot identity or claims')
    check(m['terminal_checkpoint'] is done and
          m['terminal_records'] == dict(raw_status=3 if done else None, end_utc=END if done else None,
                                        both_observed=done), 'terminal records')
    owner(folder,'.before')
    owner(folder,'.after')
    check(set(m['files']) == set(FINAL) | (set(TERMINAL) if done else set()), 'manifest files')
    for k,data in (TERMINAL.items() if done else ()):
        check(read(folder/k,1024) == read(folder/(k+'.after'),1024) == data and
              m['files'][k] == dict(size=len(data),sha256=digest(data)), 'terminal bytes')
    sizes = dict(finish=finish)
    for name,(limit,_) in FINAL.items():
        raw = read(folder/name,limit)
        check(finals[name].startswith(raw) and len(raw) >= previous.get(name,0) and
              m['files'][name] == dict(size=len(raw),sha256=digest(raw)), 'prefix mismatch')
        if name == 'serial.log':
            check(m['prompt_suffix'] == raw.endswith((boot.PROMPT,boot.PROMPT+xorg.QUERY)), 'prompt metadata')
        else:
            check(raw.endswith(b'\n'), 'partial observed line')
        sizes[name] = len(raw)
    check(sizes['runner.log'] > previous.get('runner.log',0), 'stale runner snapshot')
    rows = stats.parse(req)
    growing = exchanges(rows, sizes, done, start, finish)
    return sizes, growing, len(rows), digest(meta), digest(req)


def verify(root):
    check(not root.is_symlink() and root.is_dir(), 'archive folder')
    proofs = sorted(p for p in root.glob('proof-*') if p.name <= LAST)
    check(len(proofs)==53 and proofs[0].name == FIRST and proofs[-1].name == LAST and
          not proofs[-1].is_symlink(), 'snapshot range')
    finals = {}
    for name, (size, seal) in FINAL.items():
        data = read(proofs[-1]/name, size)
        check(len(data) == size and digest(data) == seal, 'terminal file pin')
        for pins in (ready.PREFIXES, xorg.SEALED):
            n, sha = pins[name]
            check(digest(data[:n]) == sha, 'milestone prefix')
        finals[name] = data
    chain = hashlib.sha256()
    previous = {}
    growing = requests = 0
    for folder in proofs:
        previous, g, n, snapshot_sha, request_sha = checkpoint(folder,finals,previous,chain)
        growing += g
        requests += n
    check(chain.hexdigest() == CHAIN and growing == 8 and requests == 1334, 'changed observation history')
    return dict(schema='p1-g04-closure-v1', identity=IDENTITY, end_utc=END, raw_status=3,
                observations=len(proofs), preceding_prefixes=len(proofs)-1, metadata_chain_sha256=CHAIN,
                terminal_snapshot_sha256=snapshot_sha, terminal_requests_sha256=request_sha,
                recorded_requests=requests, ranges_observing_growth=growing, snapshot_atomic=False,
                terminal_files={k:dict(size=n,sha256=pin) for k,(n,pin) in FINAL.items()},
                terminal_receipts={k:dict(size=len(data),sha256=digest(data)) for k,data in TERMINAL.items()},
                serial=serial(finals['serial.log']), runner=runner(finals['runner.log']),
                memory=memory(finals['memory-samples.tsv']), process_liveness_checked=False,
                xorg_ready_verified=False, authenticated_client_verified=False, guest_3d_verified=False,
                panel_verified=False, kde_verified=False)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    args = parser.parse_args()
    try:
        report = verify(args.archive)
    except (OSError, ValueError, TypeError, KeyError, IndexError, RecursionError, OverflowError):
        sys.exit('Rejected. The archived G04 sequence is incomplete or inconsistent.')
    print(json.dumps(report, indent=2, sort_keys=True))
