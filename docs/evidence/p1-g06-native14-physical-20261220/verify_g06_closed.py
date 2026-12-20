#!/usr/bin/env python3
"""Verify the sealed G06 closure from local files. Output metadata only."""
import argparse
from datetime import datetime
import hashlib
import json
from pathlib import Path
import re
import sys

import verify_g06_prefix as boot
import verify_g06_readiness as ready
import verify_g06_xorg as xorg
from verify_g06_prefix import check, digest, read

from g06_templates import EVIDENCE
sys.path.insert(0, str(EVIDENCE/'p1-guest-3d-interval-20261220'))
import check_submits as stats

FIRST = 'proof-20261220T045208.781957Z'
LAST = 'proof-20261220T072248.581933Z'
CHAIN = 'fd6fe3ee9f52141aa427ab4db53f916ceb1d90258cd39151c0ebd3e4264bd336'
SNAPSHOT = '7105253cde00488317078e77bf5ebcdb3c09abba5cfefa89fff2275ec9d810b0'
REQUESTS = '2968693ae3d573570fc97fe7d2c32b2250918c127488db89224d019dc3ba3508'
START_STAT = 'de49cf8b9bf259ef48a7a151da9c3ad699a9a6a403163fb3ab2bb98c17fe2757'
CONFIG = '4a26dd8e64a03035bd280b94d5820201bfa028a8f8e3ec3f751bfa939cd059e6'
START = '2026-12-20T04:50:37Z'
END = '2026-12-20T07:22:25Z'
OBSERVED = '2026-12-20T07:22:48.581933+00:00'
FINISHED = '2026-12-20T07:22:49.246021+00:00'
RIP = '0000742c480f7024'
CODE = '6c50696b89535543dbb28b3f0551eefba2beb99f10d327b2d7572c8bf096aa28'
FINAL = {
    'serial.log': (71957, '7437dfce9492534113dbc1ad669437a77dfc5e1a4659f082600d5c61a16dc472'),
    'runner.log': (4173931, '6c4bacda51c3ed10a9f9be07a33a81683f12d79e0a6255b71acdbe21d4f4bb31'),
    'memory-samples.tsv': (16477, '6922a5fe461d7a2c74fe33f6c4d21a4bbee2474a212db1c2c14a5834ec9f130d'),
}
TERMINAL = {'raw-status':b'3\n', 'end.utc':(END+'\n').encode(),
            'completion.json':(b'{"schema":"p1-g06-completion-v1","runner_raw_status":3,'
                               b'"xorg_claimed":false,"kde_claimed":false,"panel_claimed":false}\n')}
RUNNER, TICK, SUPERVISOR = 20418, 19505301, 19716
BOOT = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'
IDENTITY = dict(runner_pid=RUNNER, runner_starttime=TICK, host_boot_id=BOOT, start_utc=START)
OWNER = {'runner-pid':6, 'runner-start.stat':255, 'start.utc':21, 'host-boot-id':37}
HEADER = '97cde02bc4a407b87c947e3c03f7b5c9512aadc6e1a43084030ccffbd8aee0fe'
SIZES = dict(prompt=54512, started=58481, readiness=66684, manifests=68388)
# Indices into the complete sealed sequence, including the final checkpoint.
MILESTONES = dict(prompt=3, started=4, readiness=6, setup=7, manifests=8, dispatch=10, pending=12)
BOUNDARIES = dict(SIZES, setup=67551, dispatch=68567, pending=71957)


def serial(data):
    check(len(data) == BOUNDARIES['pending'] and data.endswith(boot.PROMPT+xorg.QUERY),
          'final prompt boundary')
    setup = ready.after_prompt(data[:BOUNDARIES['setup']], SIZES['readiness'])
    check(ready.echo(setup, 'setup') in (b'G06_XORG_SEALED\r\n'+boot.PROMPT,
                                        b'G06_XORG_SEALED\r\n'+boot.PROMPT+xorg.QUERY),
          'setup checkpoint')
    for phase, count in [('manifests',0), ('dispatch',0), ('pending',1)]:
        check(xorg.transcript(data[:BOUNDARIES[phase]], phase, SIZES) == count,
              'Xorg checkpoint')
    check(b'\r\nG02_STATUS_READY' not in data and b'G02_XORG_CLIENT_DISPATCHED' not in data
          and b'G02_XMESSAGE_EXIT' not in data and data.count(b'\r\nG02_STATUS_BEGIN\r\n') == 1
          and data.count(b'\r\nG02_STATUS_END\r\n') == 1, 'guest response')
    return dict(status_responses=1, ready_marker=False, client_dispatch_marker=False,
                supervisor_dispatch_marker=True, status_pending=True,
                retained_through_terminal=True, checkpoint_serial_bytes=BOUNDARIES)


def memory(data):
    rows = data.split(b'\n')
    check(rows[0] == b'uptime pid starttime MemFree_KiB CmaFree_KiB VmRSS_KiB VmHWM_KiB'
          and not rows[-1] and len(rows) == 306, 'memory sample boundaries')
    last = high = 0
    low = 1 << 32
    for row in rows[1:-1]:
        check(re.fullmatch(rb'\d+\.\d\d(?: \d+){6}', row), 'memory sample format')
        t, *values = row.split()
        when = int(t.replace(b'.', b''))
        pid, tick, free, cma, rss, hwm = map(int, values)
        check((pid, tick) == (RUNNER, TICK) and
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
              (5, RIP, 5286739919, 657313), 'final runtime')
    else:
        p = stats.fields(progress, 'progress', stats.PROGRESS)
        check(p.items() <= r.items() and r['status'] in (6,12) and
              8000000 <= d['retired'] < 8000000 + stats.SLICE, 'progress gap or mismatch')
    return cur


def terminal(rows, cur):
    check(len(rows) == 10, 'extra terminal record')
    check(re.fullmatch(rf'stop=unsupported guest instruction rip={RIP} retired=5286739919 '
                       r'opcode=64 memory=[0-9a-f]{16} port=0000 calls=657313', rows[0])
          and digest(rows[0].encode()) == 'd9088cb6d77ff9326a9d9b86ab16cf222696df5fe15eef7d6508bcf965aec118',
          'stop record')
    check(rows[1] == f'guest-code-fingerprint version=1 rip={RIP} window=15 length=15 complete=1 sha256={CODE}',
          'code fingerprint')
    check(rows[2] == 'hlt pending-wakes=657 pit-wakes=3833 rtc-wakes=0 idle-ticks=105174583', 'halt counters')
    check(rows[3] == ('native-presenter frame=1819 producer=1819 consumer=1819 resource=0 cursor=0 readback=0 '
          'kind=clear cause=reset resource_frames=1816 cursor_frames=0 clear_frames=3')
          and stats.CONTEXT.fullmatch(rows[4]), 'last reset')
    check(rows[5].startswith('gpu-virgl close-ok='), 'missing GPU close')
    gpu = stats.fields(rows[5], 'gpu-virgl', ('close-ok contexts-created contexts-destroyed fences commands '
          'rejected backend-failures fence-waits polls copied-from-guest copied-to-guest').split())
    check(tuple(gpu.values()) == (1,6,6,3642,3646,0,0,3642,661803,13422211072,13422211072), 'GPU counters')
    check(rows[6] == 'native-presenter capture=failed stage=closed_without_resource code=125' and
          rows[7] == 'native-presenter close frames=1819 success=1 resource_frames=1816 cursor_frames=0 clear_frames=3',
          'presenter closure')
    check(rows[8] == 'virtio-blk read=85996544 written=0 guest-flushes=0' and
          rows[9] == f'native replay total syncs={cur["emit_success"]}' and cur['emit_success']==883765686,
          'storage or final synchronization count')
    return gpu


def runner(data):
    check(data.endswith(b'\n') and b'\r' not in data, 'truncated runner')
    rows = data[:-1].decode('ascii').split('\n')
    check(digest(('\n'.join(rows[:27])+'\n').encode()) == HEADER, 'changed startup')
    # G06 used a read-only stock disk and the 9,015,808-byte G02 initramfs. The later
    # installed stock COW plan is a different boot contract.
    kernel = list(stats.INSTALLED_KERNEL)
    kernel[3] = boot.PROFILE[2]
    check(rows[0] == stats.PROBE and rows[1] == boot.PROFILE[0] and rows[2:10] == kernel
          and rows[11:13] == boot.PROFILE[3:5] and rows[14] == stats.CAPTURE.format(RUNNER),
          'G06 loader, read-only disk or capture owner')
    stats.backend(rows[13:26], RUNNER)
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
    check((progress, frames, resources, imports, contexts, syncs) == (660,1818,1816,1,3,883760000)
          and len(rows) - i == 12, 'runner coverage')
    final = sample(rows[i], rows[i+1], cur, None, syncs)
    gpu = terminal(rows[i+2:], final)
    check(final['elapsed-ns'] == 9106408164964 and final['native-blocks'] == 2323830813
          and final['cache-hits'] == 1440065127, 'final runtime metrics')
    runtime = {k:final[k] for k in ('status','retired','calls','elapsed-ns','native-blocks','cache-hits')}
    return dict(complete_runner_lines=len(rows), progress_samples=progress,
                paired_runtime_and_fixed_samples=progress+1, sync_markers=syncs//10000,
                stop='unsupported-guest-instruction', rip=RIP, fingerprint_bytes=15, fingerprint_sha256=CODE,
                final_runtime=runtime, final_fixed={k:final[k] for k in stats.FIXED}, gpu_close=gpu,
                swaps=frames+1, resource_frames=resources, cursor_frames=0, clear_frames=3, readbacks=0,
                resource_scanouts=2, resource_flushes=resources-2, imports=imports,
                gpu_submit_stats_present=False, client_attribution_verified=False,
                capture_stage='closed_without_resource', capture_code=125, capture_request_logged=False,
                disk_bytes_read=85996544, disk_bytes_written=0, guest_flushes=0)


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
        check(boot.stamp(when) <= boot.stamp(current) <= boot.stamp(finish), 'request timestamp')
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
    for name,value in [('host-boot-id',BOOT),('runner-pid',str(RUNNER)),('start.utc',START)]:
        check(read(folder/(name+when),128) == (value+'\n').encode(), 'runner identity')
    raw = read(folder/('runner-start.stat'+when),2048)
    check(digest(raw) == START_STAT, 'different start record')
    f = raw.rsplit(b') ',1)[1].split()
    check(int(raw.split()[0]) == RUNNER and int(f[1]) == SUPERVISOR and int(f[19]) == TICK,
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
    if done:
        check(start == OBSERVED and finish == FINISHED and boot.stamp(END) < boot.stamp(start)
              and digest(meta) == SNAPSHOT and digest(req) == REQUESTS, 'terminal observation')
    else:
        check(boot.stamp(START) < boot.stamp(start) < boot.stamp(finish) < boot.stamp(END),
              'nonterminal observation')
    check(datetime.fromisoformat(start).strftime('proof-%Y%m%dT%H%M%S.%fZ') == folder.name
          and previous.get('finish','') < start < finish, 'checkpoint order')
    check(m['identity'] == IDENTITY and m['expected_boot_header'] is True and
          m['identity_sha256'] == '77e69f78eeb0d2d8925d00d31593060875023df886292b45ae195134566e0b7b' and
          m['base_url'] == 'http://172.31.0.2:26414' and m['snapshot_atomic'] is False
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


def verify(root, config=None):
    check(not root.is_symlink() and root.is_dir(), 'archive folder')
    proofs = sorted(p for p in root.glob('proof-*') if p.name <= LAST)
    check(len(proofs)==14 and proofs[0].name == FIRST and proofs[-1].name == LAST and
          not proofs[-1].is_symlink(), 'snapshot range')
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
        previous, g, n, snapshot_sha, request_sha = checkpoint(folder, finals, previous, chain)
        for key, pos in MILESTONES.items():
            if index == pos:
                check(previous['serial.log'] == BOUNDARIES[key], 'milestone size')
                checkpoints[key] = snapshot_sha
        growing += g
        requests += n
    check(chain.hexdigest() == CHAIN and growing == 2 and requests == 359, 'changed observation history')
    if config is not None:
        cfg = boot.configuration(config)
        check(digest(json.dumps(cfg, sort_keys=True).encode()) == CONFIG, 'changed proof configuration')
        for key in SIZES:
            record = cfg['anchors'][key]
            check(record and record['snapshot'] == proofs[MILESTONES[key]].name and
                  record['snapshot_sha256'] == checkpoints[key], 'changed proof anchor')
        check(xorg.verify(proofs[MILESTONES['pending']], config, 'pending')['completed_polls'] == 1,
              'independent pending checkpoint')
    return dict(schema='p1-g06-closure-v1', start_utc=START, end_utc=END, raw_status=3,
                observed_utc=OBSERVED, finished_utc=FINISHED,
                wall_interval_seconds=int((boot.stamp(END)-boot.stamp(START)).total_seconds()),
                milestone_snapshot_sha256=checkpoints,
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
    parser.add_argument('--config', type=Path, help='optional independent G06 manifests configuration')
    args = parser.parse_args()
    try:
        report = verify(args.archive, args.config)
    except (OSError, ValueError, TypeError, KeyError, IndexError, RecursionError, OverflowError):
        sys.exit('Rejected. The archived G06 sequence is incomplete or inconsistent.')
    print(json.dumps(report, indent=2, sort_keys=True))
