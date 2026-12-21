#!/usr/bin/env python3
"""Offline G10 arithmetic. Optional verification accepts a single explicitly named closed file."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
SAMPLES = 'ed6636d2ee7ceb8b159334478a5b65fd0322cb17cc2ebcd77b2b6d32a193e18e'
TERMINAL = '209bf80ace7873cf9d4368fa93ca249fb7ead440096df71fe5ed6373e4194d02'
PAIRS = (441,442,455,456,580,581,595,613,614,623,633,709,720,754,755,
         772,773,780,949,951,993,994,1001,1002,1003)
# Frame -> (last complete pair before the frame, kind, cause, primary, cursor)
MARKS = {939:(441,'resource','flush',2,0),1526:(581,'resource','flush',2,0),
         1649:(613,'resource','flush',2,0),1650:(754,'cursor','cursor',2,5),
         1651:(772,'resource','scanout',4,5),1652:(772,'resource','flush',4,5),
         1653:(993,'resource','flush',4,5),1657:(1001,'resource','flush',4,5),
         1658:(1002,'clear','disable',0,5)}


def need(ok):
    if not ok:
        raise ValueError('inconsistent G10 evidence')


def load(path, length, digest):
    need(path.is_file() and not path.is_symlink() and path.stat().st_size == length)
    with path.open('rb') as f:
        data = f.read(length+1)
    need(len(data) == length and sha256(data).hexdigest() == digest)
    return data


def decode(raw):
    lines = raw.split(b'\n')
    need(lines[0] == b'pair,retired,calls,runtime_ms' and lines[-1] == b'' and len(lines)==len(PAIRS)+2)
    rows, prev = {}, (0,0,0)
    for index, line in zip(PAIRS, lines[1:-1]):
        need(re.fullmatch(rb'[1-9][0-9]*(?:,[1-9][0-9]*){3}',line))
        i,*value = map(int,line.split(b','))
        need(i == index and all(x<y<z for x,y,z in zip(prev,value,(11060846523,1650000,21061968))))
        need(value[0]-prev[0] <= (value[1]-prev[1])*8192)
        rows[i] = prev = tuple(value)
    return rows


def check_stream(raw, cuts, markers, totals):
    """Only numeric fields and event labels are examined. No source lines are printed."""
    found = {}
    n = f = 0
    prev = (0,0,0)
    pattern = rb'^runtime-stats .+\nfixed-cache-stats .+\n|^native-presenter frame=.+\n'
    for m in re.finditer(pattern,raw,re.M):
        rows = [dict(re.findall(rb'([\w_-]+)=([^\s]+)',line)) for line in m[0].splitlines()]
        if len(rows) == 1:
            a = rows[0]
            f += 1
            need(int(a[b'frame']) == int(a[b'producer']) == int(a[b'consumer']) == f)
            need(a[b'readback']==b'0')
            if f in markers:
                found[f] = (n,a[b'kind'].decode('ascii'),a[b'cause'].decode('ascii'),
                            int(a[b'resource']),int(a[b'cursor']))
            continue
        a,b = rows
        n += 1
        need(all(a[k] == b[k] for k in (b'retired',b'calls',b'final')))
        need(b[b'version']==b'2' and a[b'clock-valid']==b'1' and
             a[b'counter-overflow']==a[b'accounting-fault']==b[b'overflow']==b'0')
        need(int(a[b'final'])==int(n==totals[0]))
        current = tuple(int(a[k]) for k in (b'retired',b'calls',b'elapsed-ns'))
        need(all(x<=y for x,y in zip(prev,current)))
        if n in cuts:
            need(cuts[n][:2]==current[:2] and abs(cuts[n][2]*1000000-current[2])<=500000)
        prev = current
    need((n,f,*prev[:2])==totals and found == markers)


def calculate(data):
    def delta(start, end):
        need(start<=end)
        return [v-u for u,v in zip(data[start],data[end])]
    def interval(a,b):
        need(a[0]<=a[1]<=b[0]<=b[1])
        return [delta(a[1],b[0]),delta(a[0],b[1])]
    def frame(n):
        i=MARKS[n][0]
        return (i,i+1)
    start = {'pre_start_frame':frame(939),'manifest_cut':(455,455),'dispatch_cut':(580,580),
             'cursor':frame(1650),'new_primary':frame(1652),'ready_cut':(780,780),
             'post_client_cut':(951,951)}
    slices = [(441,455),(455,580),(580,595),(595,633),(633,720),(720,780),(780,949),(949,951)]
    early = [delta(i,j) for i,j in [(581,595),(623,633),(709,720)]]
    return dict(schema='g10-paired-margins-v1', cuts_sha256=SAMPLES,
                terminal_sha256=TERMINAL, columns=['retired','calls','runtime_ms'],
                observation_segments={f'{a}-{b}':delta(a,b) for a,b in slices},
                first_flush_after_client={k:interval(v,frame(1653)) for k,v in start.items()},
                last_flush_after_client={k:interval(v,frame(1657)) for k,v in start.items()},
                cursor_to_new_primary=interval(frame(1650),frame(1651)),
                first_flush_to_disable=interval(frame(1653),frame(1658)),
                start_anchor_sensitivity=interval((441,456),frame(1653)),
                early_poll_accounting_windows=early,
                early_poll_window_sum=[sum(c) for c in zip(*early)])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--verify-source',type=Path)
    args = parser.parse_args()
    try:
        data = decode(load(HERE/'cuts.csv',798,SAMPLES))
        if args.verify_source:
            check_stream(load(args.verify_source,9867600,TERMINAL),data,MARKS,
                         (1382,1660,11060846523,1650000))
        result = calculate(data)
    except (OSError,ValueError,TypeError,KeyError,IndexError):
        parser.error('G10 verification failed')
    sys.stdout.buffer.write((json.dumps(result,indent=2,sort_keys=True)+'\n').encode('ascii'))


if __name__ == '__main__':
    main()
