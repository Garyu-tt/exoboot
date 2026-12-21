#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Validate one closed presenter stream and report host-side resource swaps."""
import argparse
from array import array
import hashlib
import json
from pathlib import Path
import re
import sys

CAUSE = ('scanout','flush','cursor','disable','reset')
KIND = ('resource','cursor','clear')
KINDS = (1,1,2,3,3)
FRAME = 'frame producer consumer resource cursor readback kind cause resource_frames cursor_frames clear_frames'
CLOSE = 'frames success resource_frames cursor_frames clear_frames'
TIME = 'enter_ns fence_begin_ns fence_end_ns swap_begin_ns swap_end_ns consumer_ns'
TIMING = 'version frame producer consumer kind cause readback capture clock ' + TIME
STAGES = {'enter_to_fence':(0,1), 'compose_fence':(1,2), 'swap':(3,4),
          'swap_return_to_consumer':(4,5), 'enter_to_consumer':(0,5)}
MAX_BYTES = 128*1024*1024
MAX_LINE = 65536


def need(ok, message):
    if not ok:
        raise ValueError(message)


def number(s):
    need(re.fullmatch(r'0|[1-9][0-9]{0,19}',s) and int(s)<1<<64, 'invalid integer')
    return int(s)


def fields(row, keys, strings=()):
    items = [item.partition('=') for item in row.split(' ')[1:]]
    need([k for k,_,_ in items] == keys.split() and all(eq for _,eq,_ in items), 'record shape')
    return {k:v if k in strings else number(v) for k,_,v in items}


def distribution(values):
    if not values:
        return dict(n=0,p50=None,p95=None,p99=None)
    v = sorted(values)
    return dict(n=len(v), **{'p'+str(q):v[(q*len(v)-1)//100] for q in (50,95,99)})


class Window:
    def __init__(self, first, last):
        need(0 < first <= last < 1<<64,'frame range')
        self.first, self.last = first,last
        self.count = dict.fromkeys(KIND,0)
        self.good = dict.fromkeys(KIND,0)
        self.readbacks = self.captures = self.clock_faults = 0
        self.latencies = {k:{name:array('Q') for name in STAGES} for k in KIND}
        self.gaps = array('Q')
        self.previous = None

    def add(self, t, stamps):
        if not self.first <= t['frame'] <= self.last:
            return
        k = KIND[t['kind']-1]
        self.count[k] += 1
        self.readbacks += t['readback']
        self.captures += t['capture']
        self.clock_faults += 1-t['clock']
        if not t['clock'] or t['readback'] or t['capture']:
            self.previous = None
            return
        self.good[k] += 1
        for name,(a,b) in STAGES.items():
            self.latencies[k][name].append(stamps[b]-stamps[a])
        if k == 'resource':
            if self.previous is not None:
                self.gaps.append(stamps[-1]-self.previous)
            self.previous = stamps[-1]

    def summary(self, frames):
        last = frames if self.last == (1<<64)-1 else self.last
        need(self.first <= last <= frames and sum(self.count.values()) == last-self.first+1,
             'incomplete interval')
        duration = sum(self.gaps)
        return dict(schema='host-present-timing-v1', verified_stream_frames=frames,
                    first_frame=self.first,last_frame=last,frames=self.count,included=self.good,
                    readback_attempts=self.readbacks,capture_attempts=self.captures,
                    clock_faults=self.clock_faults,resource_gap_ns=distribution(self.gaps),
                    resource_gap_total_ns=duration,
                    resource_swaps_per_second=round(1e9*len(self.gaps)/duration,6) if duration else None,
                    latency_ns={k:{field:distribution(v) for field,v in times.items()}
                                for k,times in self.latencies.items()},
                    application_fps_measured=False,input_to_photon_measured=False)


def summarize(lines, first=1, last=(1<<64)-1):
    w = Window(first,last)
    opened = closed = qualification = False
    n = producer = consumer = clock_end = 0
    count = dict.fromkeys(KIND,0)
    capture = 'off'
    pending = None
    for raw in lines:
        need(len(raw) <= MAX_LINE and raw.endswith(b'\n'), 'truncated or excessive line')
        if not raw.startswith((b'native-presenter',b'present-timing')):
            continue
        row = raw[:-1].decode('ascii')
        need(not closed, 'record after close')
        if row.startswith('native-presenter open '):
            need(not opened and re.fullmatch(r'native-presenter open native=([1-9]\d*)x([1-9]\d*) '
                 r'guest=[1-9]\d*x[1-9]\d* rotation=(0|90|180|270) vendor=.+ renderer=.+ '
                 r'cpu_upload=0 readback=0',row), 'presenter open')
            opened = True
            continue
        need(opened, 'missing presenter open')
        if pending and capture != 'publishing':
            need(row.startswith('present-timing ') and len(raw)<=357, 'missing or excessive timing row')
            t = fields(row,TIMING)
            f,k,c,cap,rb = pending
            need(t['version']==1 and [t[x] for x in ('frame','producer','consumer')] == [n,producer,consumer]
                 and (t['kind'],t['cause'],t['capture'],t['readback']) == (k,c,cap,rb)
                 and t['clock'] in (0,1), 'unmatched timing')
            stamps = [t[key] for key in TIME.split()]
            if t['clock']:
                need(stamps[0]>=clock_end and stamps==sorted(stamps), 'clock order')
                clock_end = stamps[-1]
            else:
                need(not any(stamps), 'partial failed clock')
            w.add(t,stamps)
            pending = None
            continue
        if capture == 'publishing':
            f = pending[0]
            complete = (f'native-presenter capture=complete frame={n} resource={f["resource"]} '
                        f'producer={producer} consumer={consumer} files=frame.ppm,frame.json '
                        'physical_panel_observed=false performance_measurement=false')
            need(row==complete or re.fullmatch(r'native-presenter capture=failed '
                 r'stage=(clock|metadata_size|write|close|publish) code=[1-9]\d*',row),
                 'capture publication')
            capture = 'done'
            continue
        if capture == 'gl_failure':
            need(row.startswith('native-presenter frame='), 'missing GL failure frame')
        if row.startswith('native-presenter frame='):
            f = fields(row,FRAME,('kind','cause'))
            need(f['cause'] in CAUSE, 'cause')
            c = CAUSE.index(f['cause'])
            k = KINDS[c]
            kind = KIND[k-1]
            need(f['frame']==n+1 and f['kind']==kind and producer<f['producer']<=f['consumer']
                 and consumer<=f['consumer'] and f['resource']<1<<32 and f['cursor']<1<<32
                 and (kind=='clear')==(f['resource']==0), 'frame order or kind')
            n,producer,consumer = f['frame'],f['producer'],f['consumer']
            count[kind] += 1
            need(all(f[key+'_frames']==value for key,value in count.items()),'frame counters')
            failed = capture=='gl_failure'
            cap = capture in ('armed','gl_failure') and kind=='resource'
            need((not failed or cap) and f['readback']==int(qualification or (cap and not failed)),
                 'legacy readback state')
            if cap:
                capture = 'done' if failed else 'publishing'
            pending = (f,k,c,int(cap),int(qualification or cap))
        elif row.startswith('native-presenter close '):
            f = fields(row.removeprefix('native-presenter '),CLOSE)
            need(f['success']==1 and f['frames']==n and capture in ('off','done')
                 and all(f[key+'_frames']==value for key,value in count.items()),'close counters')
            closed = True
        elif row.startswith('native-presenter qualification_readback='):
            f = fields(row,'qualification_readback bytes')
            need(f['qualification_readback']==int(f['bytes']>0)
                 and (not f['bytes'] or capture=='off'), 'qualification state')
            qualification = bool(f['bytes'])
            w.previous = None
        elif row.startswith('native-presenter capture='):
            w.previous = None
            if re.fullmatch(r'native-presenter capture=configured trigger=(SIGUSR2|owner-api) '
                            r'pid=[1-9]\d* rgba_bytes=[1-9]\d* physical_panel_observed=false '
                            r'performance_measurement=false',row):
                need(capture=='off' and not qualification,'capture configuration')
                capture = 'waiting'
            elif row==f'native-presenter capture=requested after_frame={n}':
                need(capture=='waiting','capture request')
                capture = 'armed'
            else:
                m = re.fullmatch(r'native-presenter capture=failed '
                                 r'stage=(readback_gl|closed_without_resource|request_clock) code=[1-9]\d*',row)
                need(m and capture in {'readback_gl':('armed',),'closed_without_resource':('armed','waiting'),
                     'request_clock':('waiting',)}[m[1]], 'unexpected capture event')
                capture = 'gl_failure' if m[1]=='readback_gl' else 'done'
        else:
            need(re.fullmatch(r'native-presenter import resource=[1-9]\d* texture=[1-9]\d* '
                              r'size=[1-9]\d*x[1-9]\d* format=\d+ flags=\d+',row),'unexpected presenter record')
    need(closed and pending is None, 'incomplete presenter')
    return w.summary(n)


def verify(path, first=1, last=(1<<64)-1, digest=None):
    need(not path.is_symlink() and path.is_file() and 0<path.stat().st_size<=MAX_BYTES,'stream file')
    h = hashlib.sha256()
    def stream(f):
        size = 0
        while raw := f.readline(MAX_LINE+1):
            size += len(raw)
            need(size<=MAX_BYTES, 'excessive input')
            h.update(raw)
            yield raw
    with path.open('rb') as f:
        report = summarize(stream(f),first,last)
    need(digest is None or h.hexdigest()==digest, 'stream digest')
    return dict(stream_sha256=h.hexdigest(),**report)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('log',type=Path)
    p.add_argument('--first',type=int,default=1)
    p.add_argument('--last',type=int,default=(1<<64)-1)
    p.add_argument('--sha256')
    args = p.parse_args()
    try:
        print(json.dumps(verify(args.log,args.first,args.last,args.sha256),sort_keys=True,indent=2))
    except (ValueError,OSError,ArithmeticError,IndexError,KeyError):
        sys.exit('presenter timing verification failed')
