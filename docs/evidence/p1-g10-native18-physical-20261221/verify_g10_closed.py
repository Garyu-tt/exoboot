#!/usr/bin/env python3
"""Check an externally pinned, completed G10 local archive. Emit metadata only."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import types

import verify_physical_g10 as reader
import verify_g10_client_interval as interval
import check_collection as collection
import g10_timeline_02 as timeline
from verify_g10_prefix import check, digest, read, stamp
from g10_templates import EVIDENCE

boot, ready, xorg = reader.prefix, reader.ready, reader.server
src = read(EVIDENCE/'p1-guest-3d-interval-20261220'/'check_submits.py', 65536)
check(digest(src) == '7664bc65bda28a8fc617671c4d5099a693244365d1c130f81cf3f3f72525304e',
      'statistics source')
stats = types.ModuleType('g10_statistics')
exec(compile(src, 'check_submits.py', 'exec'), stats.__dict__)

VIEW = 'native-presenter view=hoag-virtual-v1 virtual=1280x720 flip_y=1 filter=linear-full-nearest-crop'
OPEN = ('native-presenter open native=720x1280 guest=1280x720 rotation=0 '
        'vendor=NVIDIA Corporation renderer=NVIDIA Tegra X1 (rev B) (nvgpu)/integrated cpu_upload=0 readback=0')
check(boot.PROFILE[5:7] == [VIEW, OPEN] and
      boot.binding.ARGV == 'e934119d1462ff0e4f7a541caae6317910136855302267ab070fb413770d3264' and
      stats.OPEN == OPEN.replace('rotation=0 ', 'rotation=90 '), 'G10 virtual contract')
# Reuse the pinned hardware, EGL context and attach checks with the G10 open
# string in a detached namespace. The original statistics module stays intact.
backend = types.FunctionType(stats.backend.__code__, dict(vars(stats), OPEN=OPEN))

OWNER = ('runner-pid', 'runner-start.stat', 'start.utc', 'host-boot-id')
PINS = ('binding_sha256','observer_identity_sha256','runner_start_stat_sha256')
LIMITS = boot.LIMITS
TERMS = ('raw-status', 'end.utc', 'completion.json')
MAX_INS, MAX_CALLS = 12000000000, 1650000
INTERVAL = 8000000
SEED = ('rng-seed-host setup-type=9 bytes=32 source=getrandom '
        'guest-consumption=unverified sensitive-diagnostics=omitted')
# The raw process exit code and the x86 runner status have different domains.
STOPS = ('ok', 'invalid argument', 'native execution unavailable', 'out of memory',
         'guest PC outside executable code', 'unsupported guest instruction',
         'guest instruction budget exhausted', 'translation failed', 'execution failed',
         'guest memory fault', 'guest page fault', 'guest interrupt or segment fault',
         'guest halted until an eligible interrupt', 'guest privilege fault',
         'guest system call or MSR fault', 'guest divide error recurred without retirement',
         'guest port I/O fault', 'host clock failure')
GPU = ('close-ok contexts-created contexts-destroyed fences commands rejected backend-failures '
       'fence-waits polls copied-from-guest copied-to-guest').split()
FAULT = {
    'cpu': ('cs:4 ss:4 segments-loaded:b rip:16 rsp:16 rbp:16 rflags:16 '
            'pf-active:b pf-no-progress:d pf-return-rsp:16'),
    'controls': ('cr2:16 cr3:16 cr3-loaded:b cr4:16 cr4-loaded:b controls-loaded:b '
                 'wp:b nx:b cr0-extra:16'),
    'access': ('mmu-status:d pf-error-valid:b pf-error:8 linear:16 table:16 memory:16 '
               'width:d mmu-machine-status:d data-machine-status:d'),
    'tables': ('idtr-loaded:b idtr:16 idt-limit:4 gdtr-loaded:b gdtr:16 gdt-limit:4 '
               'tr:4 tss:16 tss-limit:8'),
    'raw-last-interrupt': ('status:d vector:d linear:16 mmu-status:d pf-error-valid:b '
                           'pf-error:8 mmu-linear:16 mmu-table:16 machine-status:d'),
    'final-slice': 'exceptions:d interrupts:d irets:d syscalls:d sysrets:d cr3-writes:d',
}


def fault_fields(row, tag):
    schema = FAULT[tag].split()
    parts = row.split(' ')
    check(parts[0] == 'fault-'+tag and len(parts) == len(schema)+1, 'fault context')
    fields = {}
    for spec, part in zip(schema, parts[1:]):
        key, fmt = spec.split(':')
        name, sep, word = part.partition('=')
        check(name == key and sep, 'fault field')
        if fmt == 'd':
            stats.decimal(word)
        elif fmt == 'b':
            check(word in ('0','1'), 'fault boolean')
        else:
            check(re.fullmatch('[a-f0-9]{'+fmt+'}', word), 'fault word')
        fields[name] = word
    return fields


def sample(rt, fx, old, progress, syncs):
    r = stats.fields(rt, 'runtime-stats', stats.RUNTIME)
    f = stats.fields(fx, 'fixed-cache-stats', stats.KEYS + stats.FIXED + ['overflow'])
    final = progress is None
    check(r['final'] == int(final) and all(f[k] == r[k] for k in ('final','retired','calls'))
          and f['version'] == 2 and f['overflow'] == r['counter-overflow'] == r['accounting-fault'] == 0
          and r['clock-valid'] == 1 and r['results'] == r['calls'], 'statistics join or accounting')
    cur = {**r, **{k:f[k] for k in stats.FIXED}}
    counters = ['elapsed-ns','retired','calls','native-blocks','cache-hits'] + stats.FIXED
    d = stats.delta(cur, old, counters)
    stats.fixed(d)
    check(r['elapsed-ns'] and 0 < r['calls'] <= MAX_CALLS and r['retired'] <= MAX_INS
          and d['retired'] <= stats.SLICE*d['calls'] and f['emit_success']//10000 == syncs//10000
          and r['status'] < len(STOPS), 'statistics bounds')
    if not final:
        p = stats.fields(progress, 'progress', stats.PROGRESS)
        check(p.items() <= r.items() and d['elapsed-ns'] and
              INTERVAL <= d['retired'] < INTERVAL + stats.SLICE, 'progress gap or mismatch')
    else:
        check(d['retired'] < INTERVAL, 'missing progress sample')
    if old:
        # A final snapshot may immediately follow progress on the very same call.
        if d['calls']:
            check(old['status'] in (6,12) and d['elapsed-ns'], 'continued after stop')
        else:
            check(final and not any(d[k] for k in counters[1:]) and r['rip'] == old['rip']
                  and (r['status'] == old['status'] or
                       (old['status'] == 12 and r['status'] == 6 and
                        (r['calls'] == MAX_CALLS or r['retired'] == MAX_INS))), 'same-call mismatch')
    return cur


class Presenter:
    def __init__(self):
        self.images = set()
        self.frame = self.producer = self.consumer = self.imports = self.readbacks = 0
        self.count = dict(resource=0, cursor=0, clear=0)
        self.causes = dict.fromkeys(interval.KINDS, 0)
        self.requested = self.complete = self.code = self.failure = self.pending = None
        self.failed_read = False

    def event(self, row):
        if self.failed_read:
            check(row.startswith('native-presenter frame='), 'missing failed-readback swap')
        if self.pending is not None:
            check(row.startswith(('native-presenter capture=complete ', 'native-presenter capture=failed ')),
                  'readback without publication result')
        if row.startswith('native-presenter import '):
            m = interval.IMPORT.fullmatch(row)
            check(m, 'import')
            rid, tex, w, h, fmt, flags = map(stats.decimal, m.groups())
            check(all(0 < n < 1<<32 for n in (rid,tex,fmt)) and flags in (0,1)
                  and 0 < w <= 16384 and 0 < h <= 16384, 'texture bounds')
            self.images.add(rid)
            self.imports += 1
        elif row.startswith('native-presenter frame='):
            m = interval.FRAME.fullmatch(row)
            check(m, 'frame')
            n,p,c,rid,cursor,rb = map(stats.decimal, m.groups()[:6])
            kind,cause = m.group(7,8)
            check(n == self.frame+1 and self.producer < p <= c and c >= self.consumer and
                  (not rid or rid in self.images) and (not cursor or cursor in self.images)
                  and interval.KINDS[cause] == kind and
                  (kind != 'resource' or rid) and (kind != 'clear' or not rid), 'frame order or import')
            self.count[kind] += 1
            self.causes[cause] += 1
            check(tuple(map(stats.decimal, m.group(9,10,11))) == tuple(self.count.values()),
                  'presentation counters')
            armed = self.requested is not None and not self.failure and self.complete is None
            check(rb == int(armed and kind == 'resource'), 'capture state')
            if self.failed_read:
                check(kind == 'resource' and not rb, 'incorrect failed-readback swap')
                self.failed_read = False
            if rb:
                self.readbacks += 1
                self.pending = (n,rid,p,c)
            if cause == 'reset':
                self.images.clear()
            self.frame, self.producer, self.consumer = n,p,c
        elif row == f'native-presenter capture=requested after_frame={self.frame}':
            check(self.requested is None and not self.failure, 'duplicate capture')
            self.requested = self.frame
        elif row.startswith('native-presenter capture=complete '):
            check(self.pending is not None and row == (
                  'native-presenter capture=complete frame={} resource={} producer={} consumer={} '
                  'files=frame.ppm,frame.json physical_panel_observed=false performance_measurement=false'
                  ).format(*self.pending), 'unmatched capture completion')
            self.complete, self.pending = self.pending, None
        else:
            match = re.fullmatch(r'native-presenter capture=failed stage=(\w+) code=([1-9][0-9]*)', row)
            check(match and not self.failure and self.complete is None, 'unexpected presenter event')
            self.failure, self.code = match[1], stats.decimal(match[2])
            check((self.failure == 'closed_without_resource' and self.code == 125 and not self.pending)
                  or (self.failure == 'request_clock' and self.requested is None)
                  or (self.failure == 'readback_gl' and self.requested is not None and not self.pending)
                  or (self.failure in ('clock','metadata_size','write','close','publish') and self.pending),
                  'capture failure sequence')
            self.failed_read = self.failure == 'readback_gl'
            self.pending = None

    def close(self, row):
        check(not self.failed_read and (self.complete is not None or self.failure), 'capture unresolved')
        # A signal is consumed at the start of present(). A successful close
        # must then include at least that swap, even for the final reset.
        check(self.requested is None or self.frame > self.requested, 'request without swap')
        if self.complete is not None:
            outcome = 'completion_logged'
        elif self.failure == 'closed_without_resource':
            outcome = 'no_request_logged' if self.requested is None else 'request_without_resource'
        elif self.failure in ('request_clock','readback_gl'):
            outcome = self.failure + '_failed'
        else:
            outcome = 'publication_failed'
        check(row == (f'native-presenter close frames={self.frame} success=1 '
                      'resource_frames={} cursor_frames={} clear_frames={}').format(*self.count.values()),
              'presenter close')
        return dict(swaps=self.frame, resource_frames=self.count['resource'], cursor_frames=self.count['cursor'],
                    clear_frames=self.count['clear'], causes=self.causes, readbacks=self.readbacks,
                    imports=self.imports, capture_requested_after_frame=self.requested,
                    capture_request_logged=self.requested is not None,
                    capture_completion_logged=self.complete is not None, capture_failure_stage=self.failure,
                    capture_failure_code=self.code, capture_producer=self.complete[2] if self.complete else None,
                    capture_frame=self.complete[0] if self.complete else None,
                    capture_resource_id=self.complete[1] if self.complete else None,
                    capture_consumer=self.complete[3] if self.complete else None,
                    capture_outcome=outcome, capture_artifacts_verified=False)


def stop_records(rows, cur):
    status, rip = cur['status'], cur['rip']
    stop = STOPS[status]
    match = re.fullmatch(r'stop='+re.escape(stop)+rf' rip={rip} retired={cur["retired"]} '
                         r'opcode=[0-9a-f]{1,8} memory=([0-9a-f]{16}) port=[0-9a-f]{4} '
                         rf'calls={cur["calls"]}', rows[0])
    check(match, 'stop record')
    result = dict(status=status, stop=stop, rip=rip, stop_record_sha256=digest(rows[0].encode()))
    i = 1
    if status in (5,9,10,11):
        m = re.fullmatch(rf'guest-code-fingerprint version=1 rip={rip} window=15 length=([0-9]+) '
                         r'complete=([01]) sha256=([a-f0-9]{64}|unavailable)', rows[i])
        check(m, 'missing code fingerprint')
        length = stats.decimal(m[1])
        check(length <= 15 and int(m[2]) == int(length == 15)
              and (m[3] == 'unavailable') == (length == 0), 'fingerprint bounds')
        result.update(fingerprint_bytes=length, fingerprint_sha256=m[3] if length else None)
        i += 1
        if status != 5:
            # Hash the optional byte field locally. Never return fault operands.
            prefix = rows[1].replace('guest-code-fingerprint', 'fault-code').partition('sha256=')[0]
            check(rows[i].startswith(prefix+'bytes='), 'fault window')
            code = rows[i].split('bytes=',1)[1]
            check((not length and code == 'unavailable') or
                  (length and re.fullmatch('[a-f0-9]{'+str(2*length)+'}', code)
                   and digest(bytes.fromhex(code)) == m[3]), 'fault code mismatch')
            i += 1
            for tag in FAULT:
                context = fault_fields(rows[i], tag)
                if tag == 'cpu':
                    check(context['rip'] == rip, 'fault RIP')
                if tag == 'access':
                    check(context['memory'] == match[1], 'fault address')
                i += 1
    uart = rows[i].startswith('hlt uart-wakes=')
    if uart:
        stats.fields(rows[i], 'hlt', ['uart-wakes'])
        i += 1
    if uart or rows[i].startswith('hlt pending-wakes='):
        stats.fields(rows[i], 'hlt', ['pending-wakes','pit-wakes','rtc-wakes','idle-ticks'])
        i += 1
    if status == 6 and cur['calls'] == MAX_CALLS and cur['retired'] < MAX_INS:
        check(rows[i] == 'runner-call limit reached', 'missing call limit')
        i += 1
    result.update(retired_limit_reached=cur['retired']==MAX_INS, call_limit_reached=cur['calls']==MAX_CALLS)
    return i, result


def runner(data, end, owner):
    pid = owner['runner_pid']
    check(data.endswith(b'\n') and b'\r' not in data, 'truncated runner')
    rows = data[:-1].decode('ascii').split('\n')
    kernel = list(stats.INSTALLED_KERNEL)
    kernel[3] = boot.PROFILE[2]
    check(rows[0] == stats.PROBE and rows[1] == boot.PROFILE[0] and rows[2:10] == kernel and
          rows[11:13] == boot.PROFILE[3:5] and rows[13:16] == [VIEW,OPEN,stats.CAPTURE.format(pid)], 'startup')
    rtc = re.fullmatch(r'rtc-host utc=([0-9T:Z-]+) unix=([0-9]+)', rows[10])
    check(rtc and stamp(owner['start_utc']) <= stamp(rtc[1]) <= stamp(end)
          and int(stamp(rtc[1]).timestamp()) == stats.decimal(rtc[2]), 'RTC timestamp')
    i = rows.index(SEED)
    backend(rows[14:i], pid)
    i += 1
    syncs = progress = 0
    cur = {}
    presenter = Presenter()
    while not rows[i].startswith('runtime-stats '):
        line = rows[i]
        i += 1
        if presenter.pending is not None or presenter.failed_read:
            presenter.event(line)
        elif line.startswith('native syncs='):
            syncs += 10000
            m = re.fullmatch(r'native syncs=([1-9][0-9]*) last_size=[1-9][0-9]*', line)
            check(m and int(m[1]) == syncs, 'sync gap')
        elif line.startswith('progress '):
            cur = sample(rows[i], rows[i+1], cur, line, syncs)
            progress += 1
            i += 2
        elif stats.CONTEXT.fullmatch(line):
            continue
        else:
            check(not line.startswith('native-presenter capture=failed stage=closed_without_resource'),
                  'early presenter close')
            presenter.event(line)
    check(presenter.pending is None and not presenter.failed_read, 'capture interrupted before stop')
    final = sample(rows[i], rows[i+1], cur, None, syncs)
    i += 2
    consumed, report = stop_records(rows[i:], final)
    i += consumed
    while not rows[i].startswith('gpu-virgl close-ok='):
        line = rows[i]
        i += 1
        if stats.CONTEXT.fullmatch(line):
            continue
        check(line.startswith(('native-presenter frame=', 'native-presenter capture=requested ',
                               'native-presenter capture=failed stage=request_clock ')),
              'unexpected GPU teardown')
        presenter.event(line)
        if line.startswith('native-presenter frame='):
            check(' cause=reset ' in line, 'non-reset teardown')
    gpu = stats.fields(rows[i], 'gpu-virgl', GPU)
    check(gpu['close-ok'] == 1 and gpu['contexts-created'] == gpu['contexts-destroyed']
          and gpu['polls'] >= final['calls'], 'GPU closure')
    i += 1
    if rows[i] == 'native-presenter capture=failed stage=closed_without_resource code=125':
        presenter.event(rows[i])
        i += 1
    report.update(presenter.close(rows[i]))
    disk = stats.fields(rows[i+1], 'virtio-blk', ['read','written','guest-flushes'])
    check(disk['written'] == 0 and rows[i+2:] == [f'native replay total syncs={final["emit_success"]}'],
          'read-only disk or synchronization')
    return dict(**report, complete_runner_lines=len(rows), progress_samples=progress,
                presenter=dict(mode='720x1280:0:wide-y', native=[720,1280], guest=[1280,720],
                               view=[1280,720], rotation=0, flip_y=1, cpu_upload=0),
                paired_runtime_and_fixed_samples=progress+1, sync_markers=syncs//10000,
                final_runtime={k:final[k] for k in ('status','retired','calls','elapsed-ns','native-blocks','cache-hits')},
                final_fixed={k:final[k] for k in stats.FIXED}, gpu_close=gpu,
                gpu_rejections_or_failures=bool(gpu['rejected'] or gpu['backend-failures']),
                disk_bytes_read=disk['read'], disk_bytes_written=disk['written'], guest_flushes=disk['guest-flushes'],
                gpu_submit_stats_present=False, client_attribution_verified=False)


def terminal(status, end, start):
    stats.integer(status, 0, 255)
    check(re.fullmatch(r'[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z', end)
          and stamp(start) < stamp(end), 'end UTC')
    record = dict(schema='p1-g10-completion-v1', runner_raw_status=status,
                  xorg_claimed=False, kde_claimed=False, panel_claimed=False)
    return {'raw-status': f'{status}\n'.encode(), 'end.utc': (end+'\n').encode(),
            'completion.json': (json.dumps(record, separators=(',',':'))+'\n').encode()}


def exchanges(records, sizes, finals, done, start, finish, end):
    """Model the G10 request order. HEAD length can trail the GET total."""
    wanted = []
    def add(name):
        size = sizes.get(name)
        wanted.append((name, 'HEAD', 200 if size else 404, None, size))
        if size:
            wanted.append((name, 'GET', 206, [0,size-1], size))
    for k in (*OWNER,*TERMS,*LIMITS):
        add(k)
    if done:
        for k in TERMS:
            add(k)
    for k in OWNER:
        add(k)
    check(type(records) is list and len(records) == len(wanted), 'request count')
    grew = 0
    totals = {}
    when = stamp(start)
    for r,(name,method,status,rng,length) in zip(records,wanted):
        check((r['name'],r['method'],r['status'],r['requested_range']) == (name,method,status,rng)
              and type(r['status']) is int and (not rng or all(type(x) is int for x in r['requested_range'])),
              'request order')
        current = stamp(r['requested_utc'])
        check(when <= current <= stamp(finish), 'request timestamp')
        if name in TERMS and length:
            check(stamp(end) <= current, 'terminal file before end')
        when = current
        headers = stats.unique(r['headers'])
        if status != 404:
            check(headers['Content-Length'] == str(length), 'content length')
        if rng:
            match = re.fullmatch(r'bytes 0-(\d+)/(\d+)', headers['Content-Range'])
            check(match and int(match[1]) == length-1 and int(match[2]) >= length, 'range mismatch')
            if name in LIMITS:
                totals[name] = int(match[2])
            if int(match[2]) > length:
                check(name in LIMITS and not done and int(match[2]) <= len(finals[name]), 'unexpected growth')
                grew += 1
    return grew, totals


def file_info(data):
    return dict(size=len(data), sha256=digest(data))


def checkpoint(folder, finals, receipts, previous, chain, cfg, done, start_stat_sha256):
    check(folder.is_dir() and not folder.is_symlink(), 'snapshot directory')
    reader.snapshot_name(folder.name)
    meta = read(folder/'snapshot.json', 65536)
    req = read(folder/'requests.json', 65536)
    chain.update(folder.name.encode('ascii') + hashlib.sha256(meta).digest() + hashlib.sha256(req).digest())
    m = stats.parse(meta)
    start, finish = m['observed_utc'], m['finished_utc']
    check(stamp(start).strftime('proof-%Y%m%dT%H%M%S.%fZ') == folder.name
          and stamp(previous.get('finish',cfg['binding']['start_utc'])) < stamp(start) < stamp(finish),
          'checkpoint order')
    identity = {k:cfg['binding'][k] for k in boot.binding.IDENTITY}
    check(m['identity'] == identity and all(type(m['identity'][k]) is type(v) for k,v in identity.items())
          and m['expected_boot_header'] is True and m['identity_sha256'] == cfg['observer_identity_sha256']
          and m['base_url'] == boot.BASE and m['snapshot_atomic'] is False
          and m['process_liveness_claimed'] is False and m['physical_frame_claimed'] is False,
          'snapshot identity or claims')
    present = set(m['files']) & set(TERMS)
    check(set(m['files']) == set(LIMITS) | present and previous.get('present',set()) <= present
          and (not present or 'end.utc' in present) and done == (present == set(TERMS)), 'terminal order')
    status = int(receipts['raw-status']) if 'raw-status' in present else None
    end = receipts['end.utc'].strip().decode('ascii')
    expected = dict(raw_status=status, end_utc=end if 'end.utc' in present else None,
                    both_observed=status is not None)
    check(m['terminal_checkpoint'] is done and m['terminal_records'] == expected and
          all(type(m['terminal_records'][k]) is type(v) for k,v in expected.items()), 'terminal records')
    inventory = {'snapshot.json','requests.json',*LIMITS,*present}
    sizes = {}
    boot.endpoints(folder,cfg)
    for suffix in ('.before','.after'):
        for name in OWNER:
            inventory.add(name+suffix)
            body = read(folder/(name+suffix),2048)
            if name == 'runner-start.stat':
                check(digest(body) == start_stat_sha256, 'start record')
            sizes[name] = len(body)
    for name in present:
        data = receipts[name]
        check(read(folder/name,1024) == data, 'terminal file bytes')
        sizes[name] = len(data)
        if done:
            inventory.add(name+'.after')
            check(read(folder/(name+'.after'),1024) == data, 'terminal reread')
    check({f.name for f in folder.iterdir()} == inventory, 'snapshot inventory')
    for name in LIMITS:
        raw = read(folder/name, len(finals[name]))
        # A previous GET may have seen a longer total than the stored HEAD prefix.
        check(finals[name].startswith(raw) and len(raw) >= previous.get('totals',{}).get(name,0),
              'prefix mismatch')
        # The launcher waits for the runner before publishing end.utc. The
        # sampler may still append a row while the other receipts are published.
        if done or (present and name != 'memory-samples.tsv'):
            check(raw == finals[name], 'runner log after process exit')
        if name == 'serial.log':
            check(m['prompt_suffix'] is raw.endswith((boot.PROMPT,boot.PROMPT+xorg.QUERY)), 'prompt metadata')
        sizes[name] = len(raw)
    for name, info in m['files'].items():
        body = receipts[name] if name in present else finals[name][:sizes[name]]
        check(info == file_info(body) and type(info['size']) is int, 'manifest digest')
    requests = stats.parse(req)
    growing, totals = exchanges(requests,sizes,finals,done,start,finish,end)
    return dict(start=start,finish=finish,present=present,sizes=sizes,totals=totals,requests=len(requests),
                growing=growing,snapshot_sha256=digest(meta),requests_sha256=digest(req))


def transcript(data, sizes):
    """Qualify only a complete retained phase. No shell text is returned."""
    check(b'Linux version 6.8.0-151-generic ' in data and not any(tag in data for tag in boot.STALE)
          and not re.search(rb'G0[3456789]_|/run/g0[3456789]/|(?:G0[23456789]|G10)_[A-Z0-9_]*REFUSED', data),
          'different series or refusal')
    result = dict(anchor_serial_bytes=sizes, ready_marker_verified=False,
                  client_dispatch_verified=False, completed_status_responses=None)
    if 'readiness' not in sizes or xorg.DISPATCH not in data:
        check(xorg.READY not in data and b'G02_XORG_CLIENT_DISPATCHED ' not in data,
              'unbound client or status')
        return result
    key = b'\r\nG02_XORG_CLIENT_DISPATCHED '
    if key in data:
        check(data.count(key) == 1, 'repeated client')
        prefix = data[:data.index(key)]
        cut = prefix.rindex(boot.PROMPT) + len(boot.PROMPT)
        if prefix[cut:].startswith(xorg.QUERY):
            cut += len(xorg.QUERY)
        pre = data[:cut]
        count = xorg.transcript(pre, 'ready', sizes)
        display = int(pre.rsplit(b'\r\nG02_STATUS_BEGIN\r\n',1)[1].split(b'\r\n',1)[0])
        proof = interval.clients(data, pre, display)
        result.update(client_dispatch_verified=True,
                      authenticated_xdpyinfo_status=proof['authenticated_xdpyinfo_status'],
                      xmessage_execution_verified=False)
        phase = 'ready'
    elif data.endswith((boot.PROMPT,boot.PROMPT+xorg.QUERY)):
        phase = ('ready' if xorg.READY in data else
                 'pending' if b'\r\nG02_STATUS_BEGIN\r\n' in data else 'dispatch')
        count = xorg.transcript(data,phase,sizes)
    else:
        return result
    result.update(ready_marker_verified=phase=='ready',completed_status_responses=count)
    return result


def check_pins(config_sha256, binding_sha256, observer_identity_sha256, runner_start_stat_sha256):
    values = (config_sha256, binding_sha256, observer_identity_sha256, runner_start_stat_sha256)
    for value in values:
        stats.pin(value)
        check(value not in boot.binding.OLD and value not in boot.OLD_IDS, 'previous identity')
    check(len(set(values)) == len(values), 'reused digest')


def pins_from_public_index(config_sha256, ordered_pairs, *, binding_sha256,
                           observer_identity_sha256, runner_start_stat_sha256):
    """Build the pinset from an independently retained ordered inventory."""
    check_pins(config_sha256,binding_sha256,observer_identity_sha256,runner_start_stat_sha256)
    chain = hashlib.sha256()
    previous = ''
    for name, snapshot, requests in ordered_pairs:
        reader.snapshot_name(name)
        stats.pin(snapshot)
        stats.pin(requests)
        check(snapshot not in boot.binding.OLD and requests not in boot.binding.OLD,
              'stale terminal input')
        check(name > previous, 'index order')
        previous = name
        chain.update(name.encode('ascii')+bytes.fromhex(snapshot)+bytes.fromhex(requests))
    check(ordered_pairs, 'empty index')
    return dict(schema='g10-closure-inputs-v1', config_sha256=config_sha256,
                binding_sha256=binding_sha256, observer_identity_sha256=observer_identity_sha256,
                runner_start_stat_sha256=runner_start_stat_sha256,
                observations=len(ordered_pairs), first=ordered_pairs[0][0], last=ordered_pairs[-1][0],
                first_snapshot_sha256=ordered_pairs[0][1], terminal_snapshot_sha256=ordered_pairs[-1][1],
                terminal_requests_sha256=ordered_pairs[-1][2], chain_sha256=chain.hexdigest())


def joined_capture(root, config, known, finals, serial, report, *, collected, publication,
                   review, review_sha256):
    """Reproduce the independently sealed collection review within this closure chain."""
    check(serial['client_dispatch_verified'], 'collection before dispatch')
    stats.pin(review_sha256)
    review_bytes = read(review,65536)
    check(digest(review_bytes)==review_sha256, 'collection review pin')
    supplied = stats.parse(review_bytes)
    check(type(supplied) is dict and supplied['verified'] is True and supplied['phase']=='collected'
          and set(supplied['observations'])==set(interval.STAGES), 'collection review scope')
    paths = []
    for role in interval.STAGES:
        item = supplied['observations'][role]
        name = stamp(item['observed_utc']).strftime('proof-%Y%m%dT%H%M%S.%fZ')
        check(name in known and known[name][0]==item['snapshot_sha256'], 'foreign capture snapshot')
        paths.append(root/name)
    check(len(set(paths))==4 and paths==sorted(paths), 'capture observation order')
    published = read(publication,4096)
    result = collection.review(config, paths, collected, publication)
    # Comparing canonical JSON also distinguishes booleans and numeric types.
    check(json.dumps(supplied,sort_keys=True,allow_nan=False)==
          json.dumps(dict(verified=True,**result),sort_keys=True,allow_nan=False), 'collection review mismatch')
    for name in ('runner','serial'):
        source = read(collected/(name+'.log'),LIMITS[name+'.log'])
        check(digest(source)==result[name+'_sha256'] and finals[name+'.log'].startswith(source),
              'collection diverges from terminal logs')
    raw = read(collected/'receipt.json',65536)
    check(digest(raw)==result['receipt_sha256'], 'changed receipt')
    validated = stats.parse(raw)['validation']
    frame = validated['frame']
    check(validated['presenter']['view']==VIEW and validated['presenter']['open']==OPEN
          and frame['schema']=='p1-hoag-virtual-capture-v1' and frame['rotation']==0 and frame['flip_y']==1
          and frame['view']==[1280,720] and frame['crop'][2:]==[1280,720], 'wrong virtual frame')
    if report is not None:
        check(report['capture_completion_logged'] and report['readbacks']==1 and
              all(frame[key]==report['capture_'+key] for key in
                  ('frame','resource_id','producer','consumer','requested_after_frame')),
              'terminal and publication disagree')
    check(read(review,65536)==review_bytes and read(publication,4096)==published, 'collection evidence changed')
    return dict(review_sha256=review_sha256, receipt_sha256=result['receipt_sha256'],
                validation_sha256=result['validation_sha256'], publication_sha256=digest(published),
                ppm_sha256=result['ppm_sha256'], capture_producer=frame['producer'],
                capture_frame=frame['frame'], crop=frame['crop'], rotation=0, flip_y=1,
                observation_sha256={k:supplied['observations'][k]['snapshot_sha256'] for k in interval.STAGES},
                terminal_prefixes_verified=True, visual_content_reviewed=False)


def verify(root, config, pins, *, collected=None, publication=None, review=None, review_sha256=None):
    extras = dict(collected=collected, publication=publication, review=review, review_sha256=review_sha256)
    check(all(v is None for v in extras.values()) or all(v is not None for v in extras.values()),
          'incomplete optional capture inputs')
    check(type(pins) is dict and pins['schema']=='g10-closure-inputs-v1' and
          type(pins['observations']) is int and pins['observations'] > 0, 'unbound closure')
    check(root.is_dir() and not root.is_symlink(), 'archive')
    checks = {k:pins[k] for k in PINS}
    check_pins(pins['config_sha256'], **checks)
    reader.sealed(config, pins['config_sha256'])
    cfg = boot.configuration(config)
    p = cfg['binding']
    check(boot.binding.binding_sha(p) == checks['binding_sha256'] and
          cfg['observer_identity_sha256'] == checks['observer_identity_sha256'], 'different G10 owner')
    start = p['start_utc']
    folders = sorted(root.glob('proof-*'))
    check(len(folders)==pins['observations'] and folders[0].name==pins['first']
          and folders[-1].name==pins['last'] and not folders[-1].is_symlink(), 'archive extent')
    last = folders[-1]
    reader.sealed(last/'snapshot.json', pins['terminal_snapshot_sha256'])
    reader.sealed(last/'requests.json', pins['terminal_requests_sha256'])
    record = stats.parse(read(last/'snapshot.json',65536))['terminal_records']
    status, end = record['raw_status'],record['end_utc']
    receipts = terminal(status,end,start)
    finals = {name:read(last/name,limit) for name,limit in LIMITS.items()}
    chain = hashlib.sha256()
    prior, known, stages, sizes = {}, {}, {}, {}
    total = growth = 0
    intermediate = []
    index = []
    for path in folders:
        prior = checkpoint(path,finals,receipts,prior,chain,cfg,path==last,
                           checks['runner_start_stat_sha256'])
        index.append((path.name,prior['snapshot_sha256'],prior['requests_sha256']))
        known[path.name] = (prior['snapshot_sha256'],prior['sizes']['serial.log'])
        growth += prior['growing']
        total += prior['requests']
        if path != last and prior['present']:
            intermediate.append(dict(observed_utc=prior['start'], finished_utc=prior['finish'],
                snapshot_sha256=prior['snapshot_sha256'], requests_sha256=prior['requests_sha256'],
                terminal_files=sorted(prior['present']), terminal_checkpoint=False,
                logs_identical_to_terminal=all(prior['sizes'][n]==len(finals[n]) for n in LIMITS)))
    check(pins == pins_from_public_index(pins['config_sha256'], index, **checks) and
          chain.hexdigest()==pins['chain_sha256'], 'archive chain')
    for key in boot.STAGES:
        anchor = cfg['anchors'][key]
        if anchor is None:
            continue
        name = anchor['snapshot']
        check(name in known and known[name][0]==anchor['snapshot_sha256'], 'anchor outside archive')
        stages[key], sizes[key] = known[name]
        if key == 'prompt':
            boot.verify(root/name,config,True)
        elif key == 'manifests':
            xorg.verify(root/name,config,key)
        else:
            ready.verify(root/name,config,key=='started')
    serial = transcript(finals['serial.log'],sizes)
    report = None
    if status == 3:
        report = runner(finals['runner.log'],end,p)
        if report['capture_request_logged'] or report['capture_failure_stage'] == 'request_clock':
            check(serial['client_dispatch_verified'], 'capture without authenticated dispatch')
    else:
        # The wrapper may publish a signal exit or service failure. Never
        # infer a complete replay from those terminal receipts alone.
        check(not re.search(rb'(?m)^native replay total syncs=[0-9]+\n\Z', finals['runner.log'])
              or status == 2, 'unexpected exit with replay trailer')
    memory = timeline.memory(finals['memory-samples.tsv'],p)
    check(memory['samples'] <= 802, 'too many samples')
    capture = (joined_capture(root,config,known,finals,serial,report,**extras)
               if collected is not None else None)
    if capture is not None and report is not None:
        report['capture_artifacts_verified'] = True
    reader.sealed(config, pins['config_sha256'])
    return dict(schema='p1-g10-closure-v1', start_utc=start, end_utc=end, raw_status=status,
                observed_utc=prior['start'], finished_utc=prior['finish'],
                wall_interval_seconds=int((stamp(end)-stamp(start)).total_seconds()),
                binding_sha256=boot.binding.binding_sha(p), config_sha256=pins['config_sha256'],
                observations=len(folders), metadata_chain_sha256=chain.hexdigest(), milestone_snapshot_sha256=stages,
                terminal_checkpoint=True, terminal_records_reread=3, intermediate_receipts=intermediate,
                terminal_snapshot_sha256=prior['snapshot_sha256'], terminal_requests_sha256=prior['requests_sha256'],
                recorded_requests=total, ranges_observing_growth=growth, snapshot_atomic=False,
                terminal_files={k:file_info(v) for k,v in finals.items()},
                terminal_receipts={k:file_info(v) for k,v in receipts.items()},
                serial=serial, runner=report, replay_stop_verified=report is not None,
                memory=memory,
                sampler_pid_verified=False, process_liveness_checked=False, capture_artifacts_verified=capture is not None,
                capture=capture,
                xorg_ready_verified=serial['ready_marker_verified'],
                authenticated_client_verified=serial['client_dispatch_verified'],
                guest_3d_verified=False, panel_verified=False, kde_verified=False)


def cli():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('archive', type=Path)
    parser.add_argument('--config', type=Path, required=True)
    parser.add_argument('--closure-pins', type=Path, required=True)
    parser.add_argument('--closure-pins-sha256', required=True)
    for name in ('collected','publication','review'):
        parser.add_argument('--'+name, type=Path)
    parser.add_argument('--review-sha256')
    args = parser.parse_args()
    try:
        raw = read(args.closure_pins,16384)
        check(digest(raw)==args.closure_pins_sha256, 'closure pinset')
        report = verify(args.archive,args.config,stats.parse(raw),collected=args.collected,
                        publication=args.publication,review=args.review,review_sha256=args.review_sha256)
    except reader.ERRORS:
        print(json.dumps({'terminal_checkpoint':False,'replay_stop_verified':False}))
        return 2
    print(json.dumps(report,indent=2,sort_keys=True))
    return 0 if report['replay_stop_verified'] else 3


if __name__ == '__main__':
    raise SystemExit(cli())
