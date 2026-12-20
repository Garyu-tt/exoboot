#!/usr/bin/env python3
"""Verify a closed S36 prefix and a GPU interval against the same probe receipt."""
import argparse
from bisect import bisect_left, bisect_right
import hashlib
import json
from pathlib import Path
import re
import stat
import types


PREFIX = 'p1-stock-plasma-prefix-20261220'
GPU = 'p1-guest-3d-interval-20261220'
ROOT = Path(__file__).resolve().parent.parent
if not (ROOT/PREFIX).is_dir():
    ROOT = ROOT.parent/'exoboot/docs/evidence'
PREFIX_SHA = 'e4c868dd9a4e29e795226bbec143ae019f713858dd6cd3e79d12575ff03c0f6a'
GPU_SHA = '7664bc65bda28a8fc617671c4d5099a693244365d1c130f81cf3f3f72525304e'
# Published S36 profile. Change only after independent review of a new argv.
S36 = 'fdbb834aa9efd8de741ffcfb0e60666f1116df6a17f2857148ea6fd03f0a8814'


# Index only independently reviewed reports. Each entry binds a runner,
# a specific report and its compiled statistics format.
PACKAGES = {
    'e1a3e35e0fb2b5022ed3e56c048a6592ae02cec7a3a933ec1f2bd1e20ad513d3':
        ('installed1280', 'ee55ea9a45696a0877871ac9227cdfd7433a31bef2b94296e4fb33c19ce81680', 0),
    '74a22bb22cdc2f42e4bce4569fbe9b0e08c4a518468a470690ba4dd784990bd5':
        ('native15', '54238c8564fd525ca6f548b32a31f4072c083e94a1cc371a9bcc2543dabdee5e', 0),
    'cf842a4d4f7721aa663f188078007f66d289011bffccff9f963f690be3beb938':
        ('native16', '6894d821f99af30fa3b224c948f8a8243cadcb0475b5cce19671fc4854224733', 0),
    '1c6348d5547b4b0415cd146e0f88a628af53f9f1fa90b9b27fbf9a10a2589618':
        ('native17', '9249d968e7989d17d8bf5bc2b5d1b6152326a84f489e345883fd0204c47915b0', 0),
}


def candidate(evidence, binary, backing):
    need(type(binary) is str and binary in PACKAGES)
    name, seal, version = PACKAGES[binary]
    need(type(backing) is int and backing == version)
    p, _ = sources(evidence)
    path = evidence/f'p1-stock-{name}-candidate-20261220'/'report.json'
    report = p.parse(p.read(path, 65536, seal))
    package = report['package']
    need(package['binary_sha256'] == binary and package.get('reference_sha256') != binary)
    need(report['proposed_target']['sha256'] == S36 and report['cpu_controls'] == 2)
    need((report['retired'], report['calls'], report['accounting_fault']) == (262144,32,0))
    need(report['physical_execution'] is report['target_authorized'] is False)
    return dict(candidate=name, candidate_report_sha256=seal)


def need(condition):
    if not condition:
        raise ValueError('inconsistent interval')


def sources(evidence=ROOT):
    path = evidence/PREFIX/'check_prefix.py'
    info = path.lstat()
    need(stat.S_ISREG(info.st_mode) and info.st_size <= 65536)
    blob = path.read_bytes()
    need(hashlib.sha256(blob).hexdigest() == PREFIX_SHA)
    p = types.ModuleType('check_prefix')
    p.__file__ = str(path)
    exec(compile(blob, str(path), 'exec'), p.__dict__)
    return p, p.module(evidence/GPU/'check_submits.py', GPU_SHA)


def same_owner(meta, link, receipt, binary):
    i = meta['identity']
    need(i['binary_sha256'] == binary and i['argv_nul_sha256'] == S36)
    for k in ('host_pid','host_start_ticks','host_boot_id','guest_boot_id'):
        need(i[k] == receipt[k])
    for key in ('boot','prompt','ready','reply'):
        serial = link[key]['identity']
        for field in ('host_pid','host_start_ticks','host_boot_id','binary_sha256','argv_nul_sha256'):
            need(i[field] == serial[field])
        need((serial['serial_dev'],serial['serial_ino']) != (i['runner_dev'],i['runner_ino']))


def compatible_lengths(log, groups, meta, boot, lo, hi):
    """Intersect the source bounds with observations of the original file length."""
    # replay_system.c completes show_progress before show_statistics reads
    # the clock. The verified unbuffered log places each runtime row directly
    # after that progress LF. Exactly at this boundary the clock is unknown.
    boundaries = [m.end() for m in re.finditer(rb'(?m)^progress [^\n]*\n(?=runtime-stats )',log)]
    need(len(boundaries) == len(groups))
    # Accounting starts before guest output. Only use the narrowed range to
    # reject impossible histories, never to admit extra samples.
    hi = min(hi, boot-1)
    for key in ('left','right'):
        before, after = meta[key]['before'], meta[key]['after']
        # First missing progress LF means this timestamp is still pending.
        pending = bisect_right(boundaries,before['runner_bytes'])
        if pending < len(groups):
            lo = max(lo,before['monotonic_ns']-groups[pending]['elapsed-ns'])
        # One visible byte of runtime-stats establishes an existing timestamp.
        seen = bisect_left(boundaries,after['runner_bytes'])
        if seen:
            hi = min(hi,after['monotonic_ns']-groups[seen-1]['elapsed-ns'])
    need(lo <= hi)


def pre_reply(gpu, log, groups, a, meta, boot, start, reply, end, report):
    """Conservative subset of the original receipt pair. Do not edit the receipt."""
    need(start < reply < end and len(groups) > a+2)
    # One callback can be in flight at the left observation. The second new
    # callback gives a lower bound. Each observed complete prefix gives an upper.
    lo = max(0, meta['left']['before']['monotonic_ns'] - groups[a+2]['elapsed-ns'])
    hi = min(meta['left']['after']['monotonic_ns'] - groups[a]['elapsed-ns'],
             meta['right']['after']['monotonic_ns'] - groups[-1]['elapsed-ns'])
    need(0 <= lo <= hi and [lo,hi] == report['runner_clock_origin_bounds_ns'])
    compatible_lengths(log,groups,meta,boot,lo,hi)
    eligible = [n for n in range(a,len(groups))
                if start < lo+groups[n]['elapsed-ns'] and hi+groups[n]['elapsed-ns'] < end]
    need(len(eligible) >= 2)
    need(gpu.result(groups,eligible[0],eligible[-1]) == report['inside_receipt_time_bounds'])
    inside = [n for n in eligible if hi+groups[n]['elapsed-ns'] < reply]
    need(len(inside) >= 2)
    first, last = inside[0], inside[-1]
    need(groups[first]['elapsed-ns'] < groups[last]['elapsed-ns'])
    pair = gpu.result(groups,first,last)
    need(pair['delta']['resets'] == 0 and all(pair['delta'][k] > 0
         for k in ('completed','nonempty','payload-bytes')))
    return dict(eligible_samples=len(inside), first_group=first+1, last_group=last+1,
                first_bounds_ns_after_start=[groups[first]['elapsed-ns']+x-start for x in (lo,hi)],
                last_bounds_ns_after_start=[groups[last]['elapsed-ns']+x-start for x in (lo,hi)],
                reply_ns_after_start=reply-start, delta=pair['delta'])


def _interval(folder, link_sha256, receipt_sha256, interval_sha256, binary_sha256,
           evidence=ROOT, *, backing=0):
    need(type(backing) is int and backing in (0,1,2))
    p,gpu = sources(evidence)
    flags = dict(backing=backing == 1, backing_v2=backing == 2)
    # Both original verifiers consume the same sealed receipt from this folder.
    prefix = p.verify(folder,link_sha256,receipt_sha256,evidence)
    stats = gpu.archive(folder,interval_sha256,binary_sha256,receipt_sha256,**flags)
    need(prefix['compatible'] and prefix['probe_digest_record_matches'])
    need(stats['schema'] == 'p1-submit-installed1280-analysis-v1'
         and stats['recorded_stock_input_seals_match'] and stats['same_reported_owner'])
    need(prefix['receipt_sha256'] == stats['plasma_receipt_sha256'] == receipt_sha256)
    reports = {}
    for name,value in [('prefix',prefix),('submits',stats)]:
        raw = p.stdout(value)
        seal = p.digest(raw)
        need(p.read(folder/(name+'.json'),65536,seal) == raw)
        reports[name+'_sha256'] = seal
    meta = p.parse(p.read(folder/'interval.json',16384,interval_sha256))
    link = p.parse(p.read(folder/'link.json',16384,link_sha256))
    receipt = p.parse(p.read(folder/'receipt.json',8192,receipt_sha256))
    same_owner(meta,link,receipt,binary_sha256)
    # Re-read the pinned log to recover earlier samples if the published
    # receipt pair extended past the complete serial response.
    argv = p.read(folder/'argv.nul',16384,S36)
    log = p.read(folder/'runner.log',gpu.MAX_BYTES,meta['right']['prefix_sha256'])
    groups, a = gpu.scan(log,meta['left']['prefix_bytes'],meta['identity']['host_pid'],
                         gpu.arguments(argv),meta['runtime_fixed_sha256'],**flags)
    pair = pre_reply(gpu,log,groups,a,meta,link['boot']['monotonic_ns'],receipt['start_monotonic_ns'],
                     link['reply']['monotonic_ns'],receipt['end_monotonic_ns'],stats)
    return dict(schema='s36-probe-interval-review-v1', compatible=True,
                receipt_sha256=receipt_sha256, interval_sha256=interval_sha256,
                link_sha256=link_sha256, binary_sha256=binary_sha256, argv_nul_sha256=S36,
                backing_version=backing, same_recorded_owner=True,
                kwin_renderer=prefix['kwin_renderer'],
                kwin_virgl_candidate=prefix['kwin_renderer']=='virgl_candidate',
                reported_host_gl_renderer=stats['reported_host_gl_renderer'],
                device_submits_before_reply=pair,
                guest_process_overlap_proved=False, client_renderer_measured=False,
                physical_session_verified=False, hardware_acceleration_confirmed=False,
                **gpu.NO_CLAIMS, **reports)


def verify(folder, link_sha256, receipt_sha256, interval_sha256, binary_sha256,
           evidence=ROOT, *, backing=0):
    proof = candidate(evidence, binary_sha256, backing)
    result = _interval(folder, link_sha256, receipt_sha256, interval_sha256,
                       binary_sha256, evidence, backing=backing)
    return dict(result, **proof, schema='s36-probe-interval-review-v2')


def main():
    ap = argparse.ArgumentParser(description=__doc__,allow_abbrev=False)
    ap.add_argument('folder',type=Path)
    for k in ('link','receipt','interval','binary'):
        ap.add_argument('--'+k+'-sha256',required=True,action='append')
    ap.add_argument('--evidence',type=Path,action='append')
    ap.add_argument('--backing',type=int,choices=(0,1,2),action='append')
    try:
        # Never silently interpret just the last occurrence of a pin or mode.
        args = vars(ap.parse_args())
        folder = args.pop('folder')
        need(all(v is None or len(v) == 1 for v in args.values()))
        result = verify(folder, **{k:v[0] for k,v in args.items() if v is not None})
    except (OSError,ValueError,TypeError,KeyError,IndexError,AttributeError,OverflowError,RecursionError):
        print('{"compatible":false}')
        return 2
    print(json.dumps(result,indent=2,sort_keys=True))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
