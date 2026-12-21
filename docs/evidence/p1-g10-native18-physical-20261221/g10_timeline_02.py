#!/usr/bin/env python3
"""Replay every local G10 nonterminal proof through an externally pinned endpoint."""
import argparse
import json
import re
import verify_physical_g10 as v

check = v.check
CACHE = ('lookups hit_prefix hit_full misses miss_empty miss_pc miss_span miss_budget '
         'miss_system miss_bytes prefix_skip_key prefix_skip_tail prefix_probes prefix_matches '
         'prefix_short prefix_changed full_fetches full_fetch_short fetch_ad_commits fetch_ad_retries '
         'lift_attempts lift_failures emit_attempts emit_success emit_failures emitter_calls '
         'overflow_retries overflow_executions').split()
RUNTIME = ('final mode elapsed-ns clock-valid retired calls rip results native-blocks cache-hits '
           'counter-overflow status accounting-fault').split()


def pairs(row):
    fields = {}
    for item in row.split(b' ')[1:]:
        key, sep, raw = item.partition(b'=')
        k = key.decode('ascii')
        check(sep and k not in fields and re.fullmatch('[a-z0-9_-]+', k), 'duplicate or invalid field')
        if k in ('mode','rip'):
            fields[k] = raw.decode('ascii')
        else:
            check(re.fullmatch(rb'0|[1-9][0-9]{0,19}', raw) and int(raw) < 1<<64, 'counter')
            fields[k] = int(raw)
    return fields


def sequence(data, threshold):
    check(data.endswith(b'\n') and b'\r' not in data, 'incomplete timeline')
    rows = data[:-1].split(b'\n')
    prior = dict.fromkeys(CACHE, 0)
    old = dict.fromkeys(('retired','calls','elapsed-ns','native-blocks','cache-hits'), 0)
    hlt = n = 0
    check(sum(r.startswith(b'progress ') for r in rows) ==
          sum(r.startswith(b'runtime-stats ') for r in rows) == threshold > 0, 'sample counts')
    for i, row in enumerate(rows):
        if not row.startswith(b'fixed-cache-stats '):
            continue
        check(i >= 2 and rows[i-2].startswith(b'progress ') and
              rows[i-1].startswith(b'runtime-stats '), 'sample order')
        p, r, c = map(pairs, rows[i-2:i+1])
        check(set(r) == set(RUNTIME) and set(c) == set(CACHE) | {'version','retired','calls','final','overflow'},
              'unknown sample schema')
        check(r['mode']=='native' and re.fullmatch('[0-9a-f]{16}', r['rip'])
              and p['rip']==r['rip'] and r['status'] in (6,12) and r['clock-valid']==1
              and r['final']==r['accounting-fault']==r['counter-overflow']==0
              and r['results']==r['calls'], 'runtime')
        hlt += r['status'] == 12
        check(all(p[k]==r[k]==c[k] for k in ('retired','calls')) and p.items() <= r.items(),
              'inconsistent sample')
        check(c['version']==2 and c['overflow']==c['final']==0, 'cache version')
        check(all(r[k]>old[k] for k in ('elapsed-ns','retired','calls'))
              and all(r[k]>=old[k] for k in ('native-blocks','cache-hits')), 'runtime rollback')
        check(8000000 <= r['retired']-old['retired'] < 8000000+8192
              and r['retired']-old['retired'] <= 8192*(r['calls']-old['calls']), 'progress gap')
        d = {k:c[k]-prior[k] for k in CACHE}
        check(min(d.values()) >= 0 and d['hit_prefix']+d['hit_full']+d['misses']==d['lookups'],
              'cache rollback or lookups')
        check(sum(d[k] for k in CACHE[4:10]) == d['misses'], 'misses')
        check(d['prefix_probes']==d['prefix_matches']+d['prefix_short']+d['prefix_changed'],
              'prefix partition')
        check(d['emit_success']+d['emit_failures']==d['emit_attempts'] and
              d['emit_attempts']+d['overflow_retries']==d['emitter_calls'], 'emitter')
        check(all(d[a]<=d[b] for a,b in [('overflow_executions','overflow_retries'),
              ('lift_failures','lift_attempts'), ('full_fetch_short','full_fetches'),
              ('fetch_ad_retries','fetch_ad_commits')]), 'cache bounds')
        prior, old = c, r
        n += 1
    check(n==threshold, 'paired sample count')
    return dict(pairs=n, hlt_samples=hlt, **{k:prior[k] for k in ('lookups','misses','miss_pc','emitter_calls')})


def memory(data, owner):
    rows = data.split(b'\n')
    check(not rows[-1] and rows[0]==b'uptime pid starttime MemFree_KiB CmaFree_KiB VmRSS_KiB VmHWM_KiB',
          'memory table')
    old = peak = gap = 0
    least = 1<<32
    for line in rows[1:-1]:
        check(re.fullmatch(rb'\d+\.\d\d(?: \d+){6}',line), 'invalid memory row')
        t, *fields = line.split()
        when = int(t.replace(b'.',b''))
        pid, tick, free, cma, rss, hwm = map(int, fields)
        check(pid==owner['runner_pid'] and tick==owner['runner_starttime'] and
              when>=tick and when>old and free>=cma and hwm>=rss>0 and hwm>=peak,
              'memory owner, time or counter')
        if old:
            gap = max(gap, when-old)
        old, peak, least = when, hwm, min(least, free-cma)
    check(0 < gap < 9000, 'insufficient observations or excessive gap')
    return dict(samples=len(rows)-2,peak_sampled_hwm_kib=peak,min_general_kib=least,
                max_gap_seconds=gap/100)


def review(reader, token, pin, config_sha256):
    v.snapshot_name(token)
    config = reader.anchor('manifests')
    v.sealed(config, config_sha256)
    current, cfg = reader.previous('dispatch')
    check(current == config, 'wrong manifests')
    paths = sorted(p for p in reader.obs.glob('proof-*') if p.name <= token)
    check(paths and paths[0].name == reader.initial and paths[-1].name == token, 'timeline extent')
    files = {}
    finish = None
    chain = []
    seen = set()
    for path in paths:
        check(not path.is_symlink() and path.is_dir(), 'checkpoint directory')
        logs, report, begin, end = reader.snapshot(path.name, pin if path.name==token else
                                                    v.digest(path/'snapshot.json'))
        check(finish is None or finish<begin, 'overlapping snapshots')
        check(all(logs[name].startswith(data) for name,data in files.items()), 'historical fork')
        files, finish = logs, end
        chain.append(report['snapshot_sha256'])
        seen.add(path.name)
    for name,item in cfg['anchors'].items():
        if item is None:
            check(name=='started','missing required anchor')
            continue
        check(item['snapshot'] in seen and v.digest(reader.obs/item['snapshot']/'snapshot.json')
              == item['snapshot_sha256'], 'anchor missing')
    anchor = cfg['anchors']['manifests']
    reader.verify('manifests',anchor['snapshot'],anchor['snapshot_sha256'])
    check(chain[-1]==pin and v.digest(config)==config_sha256, 'changed terminal boundary')
    report.update(count=len(chain),chain=v.sha(''.join(chain).encode()),
                  memory=memory(files['memory-samples.tsv'],cfg['binding']),
                  cache=sequence(files['runner.log'],report['runtime']['samples_checked']))
    return report


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    v.add_pins(p)
    p.add_argument('--config-sha256', required=True)
    p.add_argument('proof')
    p.add_argument('sha256')
    args = p.parse_args()
    try:
        result = review(v.Reader(args.pins, args.pins_sha256),args.proof,args.sha256,args.config_sha256)
    except v.ERRORS:
        print(json.dumps({'verified':False}))
        raise SystemExit(2)
    print(json.dumps(result, indent=2))
