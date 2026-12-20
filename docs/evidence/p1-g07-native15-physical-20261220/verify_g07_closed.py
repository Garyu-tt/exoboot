#!/usr/bin/env python3
"""Verify the sealed G07 closure from local files. Output metadata only."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import sys

import verify_physical_g07 as sealed
import verify_g07_prefix as boot
import verify_g07_readiness as ready
import verify_g07_xorg as xorg
from verify_g07_prefix import check, digest, read

from g07_templates import EVIDENCE
STATS = EVIDENCE/'p1-guest-3d-interval-20261220'
check(digest(read(STATS/'check_submits.py', 65536)) ==
      '7664bc65bda28a8fc617671c4d5099a693244365d1c130f81cf3f3f72525304e', 'statistics source')
sys.path.insert(0, str(STATS))
import check_submits as stats

FIRST = 'proof-20261220T110323.651360Z'
TRANSITION = 'proof-20261220T135149.822432Z'
LAST = 'proof-20261220T135209.085667Z'
CHAIN = '077ede2a3fff87b2d235f47c913af5480f41abafe003509ecaceecb4888a5845'
PENDING = 'd2713b29c17524159505840f830c5c6bffcf9ff5c8fef01d2192a7a38eecbc1f'
INTERIM = '0d851efff318f6108d43892b555a9a92f2090f60f8d8695b6662c05c674a300f'
INTERIM_REQUESTS = 'ba40748ebc628f5733aa1646b4fb7e47f89639ed636c02ee36fe604cb73dc138'
SNAPSHOT = '6c21b4b1a028c640317020a6df0661f84b757e604e8eb46ff4ab8ce6fac33281'
REQUESTS = 'c032010b8d1acfdb0686c0cdf915a0d42291e67412d97c8caddd6d058558d115'
START_STAT = 'a477271d8234e8402d311b588effaa22afc451e69c9f283fef15370b7e6d8a7a'
IDENTITY_SHA = 'b74afc5449ee0cf552bdb9e7f08544275883d7daf1a144507b00ceffa53405e3'
CONFIG = '725d8e0851ae754bd87016e40d46d42b165f905305845f23694a422a0a4b3064'
START = '2026-12-20T11:02:01Z'
END = '2026-12-20T13:51:36Z'
INTERIM_START = '2026-12-20T13:51:49.822432+00:00'
INTERIM_END = '2026-12-20T13:51:50.370555+00:00'
OBSERVED = '2026-12-20T13:52:09.085667+00:00'
FINISHED = '2026-12-20T13:52:09.624215+00:00'
RIP = '0000741b801dfbb1'
CODE = '038329503c06bea54cf64b27c10670dda390c3361e384beb666d5957c7ae5219'
FINAL = {
    'serial.log': (80409, '609a63253d8bce96ff5a440e61dfda7f951420fb032b0464baee108a36501df3'),
    'runner.log': (4659862, '87f201407a42ae5820a6517338b275ecc38b86cc1297bc8f1c44430c748145da'),
    'memory-samples.tsv': (18421, '60a92c240c538ea4d025b14f4ec1f07059eacf388b135fc34e911570bd3e5e82'),
}
TERMINAL = {'raw-status':b'3\n', 'end.utc':(END+'\n').encode(),
            'completion.json':(b'{"schema":"p1-g07-completion-v1","runner_raw_status":3,'
                               b'"xorg_claimed":false,"kde_claimed":false,"panel_claimed":false}\n')}
OWNER = {'runner-pid':6, 'runner-start.stat':255, 'start.utc':21, 'host-boot-id':37}
HEADER = '8c60751b29f6a4466064ca086290ad0bfdf185c01c119b5706f52d0980a79a46'
SIZES = dict(prompt=54698, started=58623, readiness=66826, manifests=68530)
# Zero-based positions in the sealed archive. The first two status responses
# are separate checkpoints, never inferred from the last response.
MILESTONES = dict(prompt=13, started=24, readiness=34, setup=37, manifests=41,
                  dispatch=44, pending_1=46, pending_2=57, pending=61)
BOUNDARIES = dict(SIZES, setup=67693, dispatch=68709, pending_1=72099, pending_2=77118, pending=80409)


def serial(data):
    check(len(data) == BOUNDARIES['pending'] and data.endswith(boot.PROMPT+xorg.QUERY),
          'final prompt boundary')
    setup = ready.after_prompt(data[:BOUNDARIES['setup']], SIZES['readiness'])
    check(ready.echo(setup, 'setup') in (b'G07_XORG_SEALED\r\n'+boot.PROMPT,
                                        b'G07_XORG_SEALED\r\n'+boot.PROMPT+xorg.QUERY),
          'setup checkpoint')
    ready.pre_help(data[:SIZES['started']], SIZES['prompt'])
    for key, count in [('manifests',0), ('dispatch',0), ('pending_1',1), ('pending_2',2), ('pending',3)]:
        check(xorg.transcript(data[:BOUNDARIES[key]], 'pending' if count else key, SIZES) == count,
              'Xorg checkpoint')
    check(b'\r\nG02_STATUS_READY' not in data and b'G02_XORG_CLIENT_DISPATCHED' not in data
          and b'G02_XMESSAGE_EXIT' not in data and data.count(b'\r\nG02_STATUS_BEGIN\r\n') == 3
          and data.count(b'\r\nG02_STATUS_END\r\n') == 3, 'guest response')
    return dict(status_responses=3, ready_marker=False, client_dispatch_marker=False,
                supervisor_dispatch_marker=True, status_pending=True,
                retained_through_terminal=True, checkpoint_serial_bytes=BOUNDARIES)


def memory(data, identity):
    rows = data.split(b'\n')
    check(rows[0] == b'uptime pid starttime MemFree_KiB CmaFree_KiB VmRSS_KiB VmHWM_KiB'
          and not rows[-1] and len(rows) == 342, 'memory sample boundaries')
    last = high = 0
    low = 1 << 32
    for row in rows[1:-1]:
        check(re.fullmatch(rb'\d+\.\d\d(?: \d+){6}', row), 'memory sample format')
        t, *values = row.split()
        when = int(t.replace(b'.', b''))
        pid, tick, free, cma, rss, hwm = map(int, values)
        check((pid, tick) == (identity['runner_pid'], identity['runner_starttime']) and
              (when - last in (3000, 3001) if last else when == tick+1), 'sample owner or cadence')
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
              (5, RIP, 5831241971, 723414), 'final runtime')
    else:
        p = stats.fields(progress, 'progress', stats.PROGRESS)
        check(p.items() <= r.items() and r['status'] in (6,12) and
              8000000 <= d['retired'] < 8000000 + stats.SLICE, 'progress gap or mismatch')
    return cur


def terminal(rows, cur):
    check(len(rows) == 10, 'extra terminal record')
    check(re.fullmatch(rf'stop=unsupported guest instruction rip={RIP} retired=5831241971 '
                       r'opcode=f memory=[0-9a-f]{16} port=0000 calls=723414', rows[0])
          and digest(rows[0].encode()) == '8d8b592a07d2d9b81670dc7311b74277e69c628a13069d2a73c4a6db1f17876f',
          'stop record')
    check(rows[1] == f'guest-code-fingerprint version=1 rip={RIP} window=15 length=15 complete=1 sha256={CODE}',
          'code fingerprint')
    check(rows[2] == 'hlt pending-wakes=342 pit-wakes=1967 rtc-wakes=0 idle-ticks=53450775', 'halt counters')
    check(rows[3] == ('native-presenter frame=1599 producer=1599 consumer=1599 resource=0 cursor=0 readback=0 '
          'kind=clear cause=reset resource_frames=1596 cursor_frames=0 clear_frames=3')
          and stats.CONTEXT.fullmatch(rows[4]), 'last reset')
    check(rows[5].startswith('gpu-virgl close-ok='), 'missing GPU close')
    gpu = stats.fields(rows[5], 'gpu-virgl', ('close-ok contexts-created contexts-destroyed fences commands '
          'rejected backend-failures fence-waits polls copied-from-guest copied-to-guest').split())
    check(tuple(gpu.values()) == (1,7,7,3225,3229,0,0,3225,725723,11980148736,11980148736), 'GPU counters')
    check(rows[6] == 'native-presenter capture=failed stage=closed_without_resource code=125' and
          rows[7] == 'native-presenter close frames=1599 success=1 resource_frames=1596 cursor_frames=0 clear_frames=3',
          'presenter closure')
    check(rows[8] == 'virtio-blk read=93541376 written=0 guest-flushes=0' and
          rows[9] == f'native replay total syncs={cur["emit_success"]}' and cur['emit_success']==1007294290,
          'storage or final synchronization count')
    return gpu


def runner(data, pid):
    check(data.endswith(b'\n') and b'\r' not in data, 'truncated runner')
    rows = data[:-1].decode('ascii').split('\n')
    check(digest(('\n'.join(rows[:27])+'\n').encode()) == HEADER, 'changed startup')
    # G07 used a read-only stock disk and the 9,015,808-byte G02 initramfs. The later
    # installed stock COW plan is a different boot contract.
    kernel = list(stats.INSTALLED_KERNEL)
    kernel[3] = boot.PROFILE[2]
    check(rows[0] == stats.PROBE and rows[1] == boot.PROFILE[0] and rows[2:10] == kernel
          and rows[11:13] == boot.PROFILE[3:5] and rows[14] == stats.CAPTURE.format(pid),
          'G07 loader, read-only disk or capture owner')
    stats.backend(rows[13:26], pid)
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
    check((progress, frames, resources, imports, contexts, syncs) == (728,1598,1596,1,4,1007290000)
          and len(rows) - i == 12, 'runner coverage')
    final = sample(rows[i], rows[i+1], cur, None, syncs)
    gpu = terminal(rows[i+2:], final)
    check(final['elapsed-ns'] == 10172811072578 and final['native-blocks'] == 2585808581
          and final['cache-hits'] == 1578514291, 'final runtime metrics')
    runtime = {k:final[k] for k in ('status','retired','calls','elapsed-ns','native-blocks','cache-hits')}
    return dict(complete_runner_lines=len(rows), progress_samples=progress,
                paired_runtime_and_fixed_samples=progress+1, sync_markers=syncs//10000,
                stop='unsupported-guest-instruction', rip=RIP, fingerprint_bytes=15, fingerprint_sha256=CODE,
                final_runtime=runtime, final_fixed={k:final[k] for k in stats.FIXED}, gpu_close=gpu,
                swaps=frames+1, resource_frames=resources, cursor_frames=0, clear_frames=3, readbacks=0,
                resource_scanouts=2, resource_flushes=resources-2, imports=imports,
                gpu_submit_stats_present=False, client_attribution_verified=False,
                capture_stage='closed_without_resource', capture_code=125, capture_request_logged=False,
                disk_bytes_read=93541376, disk_bytes_written=0, guest_flushes=0)


def exchanges(reqs, sizes, done, start, finish, *, interim=False):
    """The range may end before a growing file's newer size in the GET header."""
    check(not (done and interim), "ambiguous terminal state")
    expected = []
    def add(name, size):
        expected.append((name, 'HEAD', 200 if size else 404, None, size))
        if size:
            expected.append((name, 'GET', 206, [0,size-1], size))
    for k,v in OWNER.items():
        add(k,v)
    for k,v in TERMINAL.items():
        add(k,len(v) if done or (interim and k != 'completion.json') else 0)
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
        check(boot.stamp(when) <= boot.stamp(current) <= boot.stamp(finish), 'request timestamp')
        when = current
        headers = stats.unique(r['headers'])
        if status != 404:
            check(headers['Content-Length'] == str(length), 'content length')
        if rng:
            match = re.fullmatch(r'bytes 0-(\d+)/(\d+)', headers['Content-Range'])
            check(match and int(match[1]) == length-1 and int(match[2]) >= length, 'range mismatch')
            if int(match[2]) > length:
                check(name in FINAL and not (done or interim) and int(match[2]) <= FINAL[name][0], 'unexpected growth')
                grew += 1
    return grew


def owner(folder, when, identity):
    for name,key in [('host-boot-id','host_boot_id'),('runner-pid','runner_pid'),('start.utc','start_utc')]:
        check(read(folder/(name+when),128) == (str(identity[key])+'\n').encode(), 'runner identity')
    raw = read(folder/('runner-start.stat'+when),2048)
    check(digest(raw) == START_STAT, 'different start record')
    f = raw.rsplit(b') ',1)[1].split()
    check(int(raw.split()[0]) == identity['runner_pid'] and int(f[1]) > 1
          and int(f[19]) == identity['runner_starttime'], 'different runner')
    return int(f[1])


def receipts(done, interim):
    check(not (done and interim), 'terminal states overlap')
    if done:
        return TERMINAL
    return {k:v for k,v in TERMINAL.items() if k != 'completion.json'} if interim else {}


def checkpoint(folder, finals, previous, chain, identity):
    done = folder.name == LAST
    interim = folder.name == TRANSITION
    stopped = done or interim
    present = receipts(done, interim)
    expected = {'snapshot.json','requests.json',*FINAL,*present}
    for ending in ('.before','.after'):
        expected.update(k+ending for k in OWNER)
    if done:
        expected.update(k+'.after' for k in TERMINAL)
    check(folder.is_dir() and not folder.is_symlink() and {f.name for f in folder.iterdir()} == expected,
          'changed checkpoint inventory')
    meta = read(folder/'snapshot.json', 65536)
    req = read(folder/'requests.json', 65536)
    chain.update(folder.name.encode('ascii') + hashlib.sha256(meta).digest() + hashlib.sha256(req).digest())
    m = stats.parse(meta)
    start, finish = m['observed_utc'], m['finished_utc']
    if done:
        check(start == OBSERVED and finish == FINISHED and boot.stamp(END) < boot.stamp(start)
              and digest(meta) == SNAPSHOT and digest(req) == REQUESTS, 'terminal observation')
        check(previous.get('finish') == INTERIM_END, 'missing intermediate observation')
    elif interim:
        check(start == INTERIM_START and finish == INTERIM_END and boot.stamp(END) < boot.stamp(start)
              and digest(meta) == INTERIM and digest(req) == INTERIM_REQUESTS, 'intermediate observation')
    else:
        check(boot.stamp(START) < boot.stamp(start) < boot.stamp(finish) < boot.stamp(END),
              'nonterminal observation')
    check(boot.stamp(start).strftime('proof-%Y%m%dT%H%M%S.%fZ') == folder.name
          and boot.stamp(previous.get('finish',START)) < boot.stamp(start) < boot.stamp(finish),
          'checkpoint order')
    check(m['identity'] == identity and m['expected_boot_header'] is True and
          m['identity_sha256'] == IDENTITY_SHA and m['base_url'] == boot.BASE and m['snapshot_atomic'] is False
          and m['process_liveness_claimed'] is False and m['physical_frame_claimed'] is False,
          'snapshot identity or claims')
    check(m['terminal_checkpoint'] is done and
          m['terminal_records'] == dict(raw_status=3 if stopped else None, end_utc=END if stopped else None,
                                        both_observed=stopped), 'terminal records')
    supervisor = owner(folder,'.before',identity)
    check(owner(folder,'.after',identity) == supervisor, 'changed supervisor')
    check(set(m['files']) == set(FINAL) | set(present), 'manifest files')
    for k,data in present.items():
        check(read(folder/k,1024) == data and
              m['files'][k] == dict(size=len(data),sha256=digest(data)), 'terminal bytes')
        if done:
            check(read(folder/(k+'.after'),1024) == data, 'terminal reread')
    sizes = dict(finish=finish, supervisor=supervisor)
    for name,(limit,_) in FINAL.items():
        raw = read(folder/name,limit)
        check(finals[name].startswith(raw) and len(raw) >= previous.get(name,0) and
              m['files'][name] == dict(size=len(raw),sha256=digest(raw)), 'prefix mismatch')
        if stopped:
            check(raw == finals[name] and (not done or previous.get(name)==limit), 'unstable final log')
        if name == 'serial.log':
            check(m['prompt_suffix'] is raw.endswith((boot.PROMPT,boot.PROMPT+xorg.QUERY)), 'prompt metadata')
        else:
            check(raw.endswith(b'\n'), 'partial observed line')
        sizes[name] = len(raw)
    if not done:
        check(sizes['runner.log'] > previous.get('runner.log',0), 'stale runner snapshot')
    rows = stats.parse(req)
    growing = exchanges(rows, sizes, done, start, finish, interim=interim)
    return sizes, growing, len(rows), digest(meta), digest(req)


def verify(root, config=None):
    check(not root.is_symlink() and root.is_dir(), 'archive folder')
    proofs = sorted(p for p in root.glob('proof-*') if p.name <= LAST)
    check(len(proofs)==64 and proofs[0].name == FIRST and proofs[-2].name == TRANSITION
          and proofs[-1].name == LAST and not proofs[-1].is_symlink(), 'snapshot range')
    raw = read(proofs[-1]/'snapshot.json', 65536)
    check(digest(raw) == SNAPSHOT, 'terminal snapshot pin')
    identity = stats.parse(raw)['identity']
    check(set(identity) == set(boot.binding.IDENTITY) and identity['start_utc'] == START, 'owner fields')
    finals = {}
    for name, (size, seal) in FINAL.items():
        data = read(proofs[-1]/name, size)
        check(len(data) == size and digest(data) == seal, 'terminal file pin')
        finals[name] = data
    chain = hashlib.sha256()
    previous = {}
    growing = requests = 0
    checkpoints = {}
    for index,folder in enumerate(proofs):
        previous, g, n, snapshot_sha, request_sha = checkpoint(folder, finals, previous, chain, identity)
        for key, pos in MILESTONES.items():
            if index == pos:
                check(previous['serial.log'] == BOUNDARIES[key], 'milestone size')
                checkpoints[key] = snapshot_sha
        growing += g
        requests += n
    check(checkpoints['pending'] == PENDING and chain.hexdigest() == CHAIN and
          growing == 6 and requests == 1611, 'changed observation history')
    if config is not None:
        check(digest(read(config,16384)) == CONFIG, 'changed proof configuration')
        cfg = boot.configuration(config)
        check(cfg['supervisor_pid'] == previous['supervisor'] and
              cfg['observer_identity_sha256'] == IDENTITY_SHA and
              all(cfg['binding'][k] == v for k,v in identity.items()), 'configuration identity')
        for key in SIZES:
            record = cfg['anchors'][key]
            check(record and record['snapshot'] == proofs[MILESTONES[key]].name and
                  record['snapshot_sha256'] == checkpoints[key], 'changed proof anchor')
        for count, key in enumerate(('pending_1','pending_2','pending'),1):
            check(xorg.verify(proofs[MILESTONES[key]], config, 'pending')['completed_polls'] == count,
                  'independent pending checkpoint')
    return dict(schema='p1-g07-closure-v1', start_utc=START, end_utc=END, raw_status=3,
                observed_utc=OBSERVED, finished_utc=FINISHED,
                wall_interval_seconds=int((boot.stamp(END)-boot.stamp(START)).total_seconds()),
                milestone_snapshot_sha256=checkpoints,
                observations=len(proofs), preceding_prefixes=len(proofs)-1, metadata_chain_sha256=CHAIN,
                intermediate_stop=dict(observed_utc=INTERIM_START, finished_utc=INTERIM_END,
                    snapshot_sha256=INTERIM, requests_sha256=INTERIM_REQUESTS, raw_status=3, end_utc=END,
                    completion_head_status=404, terminal_checkpoint=False, requests=27,
                    logs_identical_to_terminal=True),
                terminal_checkpoint=True, terminal_records_reread=3,
                terminal_snapshot_sha256=snapshot_sha, terminal_requests_sha256=request_sha,
                recorded_requests=requests, ranges_observing_growth=growing, snapshot_atomic=False,
                terminal_files={k:dict(size=n,sha256=pin) for k,(n,pin) in FINAL.items()},
                terminal_receipts={k:dict(size=len(data),sha256=digest(data)) for k,data in TERMINAL.items()},
                serial=serial(finals['serial.log']), runner=runner(finals['runner.log'],identity['runner_pid']),
                memory=memory(finals['memory-samples.tsv'],identity), process_liveness_checked=False,
                xorg_ready_verified=False, authenticated_client_verified=False, guest_3d_verified=False,
                panel_verified=False, kde_verified=False)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('--config', type=Path, help='optional independent G07 manifests configuration')
    args = parser.parse_args()
    try:
        report = verify(args.archive, args.config)
    except (OSError, ValueError, TypeError, KeyError, IndexError, RecursionError, OverflowError):
        sys.exit('Rejected. The archived G07 sequence is incomplete or inconsistent.')
    print(json.dumps(report, indent=2, sort_keys=True))
