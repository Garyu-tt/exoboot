#!/usr/bin/env python3
"""Offline review of a closed wide-y session interval on the installed1280 profile."""
import argparse
import hashlib
import json
from pathlib import Path
import stat
import types

HERE = Path(__file__).resolve().parent
WIDE_SHA = '05761a861ce4b7fa6d38785c3c34b79983f2d8257a64a9e932ccd2d4a4fc0dd2'
CROSS_SHA = '94e9bb1e88c0ff244215dfe69be67778992053a365c0f5e10042700a7f05fbfc'
CROSS = 'p1-stock-plasma-interval-20261220/check_interval.py'
REPORT = 'p1-stock-native18-candidate-20261221/observed/report.json'
REPORT_SHA = 'ca78d066e0e8cd732dcb817983e09a177f2486f944a482da7c7a235b3e84f220'
S36 = '5693e18403d864f8a50b65c9b91aa8793bc124a651aac06b655dff6aa0eff76f'
REFERENCE = '9249d6026ca55a9f921cdcc647166d8ac8c8ef567ce50d311aea79c7d322a015'


def need(condition):
    if not condition:
        raise ValueError('inconsistent wide-y interval')


def load_parser():
    path = HERE/'check_wide_submits.py'
    info = path.lstat()
    need(stat.S_ISREG(info.st_mode) and info.st_size <= 65536)
    raw = path.read_bytes()
    need(hashlib.sha256(raw).hexdigest()==WIDE_SHA)
    mod = types.ModuleType('wide_submits')
    mod.__file__ = str(path)
    exec(compile(raw,str(path),'exec'),mod.__dict__)
    need(mod.ARGV_SHA==S36 and mod.SELECTOR=='720x1280:0:wide-y')
    return mod


w = load_parser()
ROOT = w.ROOT


def shared(evidence):
    cross = w.source(evidence/CROSS, CROSS_SHA)
    need(cross.S36==w.BASE and cross.GPU_SHA==w.PARSER_SHA)
    # The original same_owner function compares the selected argument hash
    # at all four serial observations and the independent runner observation.
    cross.S36 = S36
    return cross


def candidate(evidence, binary, backing):
    need(type(binary) is str and binary==w.BINARY_SHA and binary!=REFERENCE)
    need(type(REPORT_SHA) is str and len(REPORT_SHA)==64)
    need(type(backing) is int and backing==0)
    p,_ = shared(evidence).sources(evidence)
    report = p.parse(p.read(evidence/REPORT,65536,REPORT_SHA))
    package = report['package']
    need(package['binary_sha256']==binary and package['reference_sha256']==REFERENCE)
    target=report['proposed_target']
    need((target['sha256'],target['bytes'])==(S36,1046) and report['cpu_controls']==2)
    need((report['retired'],report['calls'],report['accounting_fault'])==(262144,32,0))
    need(report['physical_execution'] is report['target_authorized'] is report['guest_3d'] is False)
    need(report['pins_sha256']=='b77750e77d643cdf1d80e6a0efd26c233176b181632d5dd14ce5eb747d67dcbc')
    need(report['output_option']=='--gpu-output=720x1280:0:wide-y')
    need(target['issued'] is target['network'] is False and target['argc_with_loader']==30)
    need(report['disk_read']==report['disk_written']==0)
    return dict(candidate='native18',candidate_report_sha256=REPORT_SHA)


def _interval(folder, link_sha256, receipt_sha256, interval_sha256, binary_sha256,
           evidence=ROOT, *, backing=0):
    need(type(backing) is int and backing == 0)
    cross = shared(evidence)
    p,_ = cross.sources(evidence)
    gpu = w._parser(evidence)
    flags = dict(backing=False,backing_v2=False)
    # Both original verifiers consume the same sealed receipt from this folder.
    prefix = p.verify(folder,link_sha256,receipt_sha256,evidence)
    stats = w.archive(folder,interval_sha256,binary_sha256,receipt_sha256,evidence=evidence)
    need(prefix['compatible'] and prefix['probe_digest_record_matches'])
    need(stats['schema'] == w.SCHEMA and stats['argv_nul_sha256']==S36
         and stats['backing_version']==backing and stats['output']==w.SELECTOR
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
    cross.same_owner(meta,link,receipt,binary_sha256)
    # Re-read the pinned log to recover earlier samples if the published
    # receipt pair extended past the complete serial response.
    argv = p.read(folder/'argv.nul',16384,S36)
    log = p.read(folder/'runner.log',gpu.MAX_BYTES,meta['right']['prefix_sha256'])
    groups, a = gpu.scan(log,meta['left']['prefix_bytes'],meta['identity']['host_pid'],
                         gpu.arguments(argv),meta['runtime_fixed_sha256'],**flags)
    pair = cross.pre_reply(gpu,log,groups,a,meta,link['boot']['monotonic_ns'],receipt['start_monotonic_ns'],
                     link['reply']['monotonic_ns'],receipt['end_monotonic_ns'],stats)
    return dict(schema='s36-wide-y-interval-review-v1', output=w.SELECTOR,
                panel_orientation_verified=False, compatible=True,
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
    return dict(result, **proof, schema='s36-wide-y-interval-review-v2')


def main():
    ap = argparse.ArgumentParser(description=__doc__,allow_abbrev=False)
    ap.add_argument('folder',type=Path)
    for k in ('link','receipt','interval','binary'):
        ap.add_argument('--'+k+'-sha256',required=True,action='append')
    ap.add_argument('--evidence',type=Path,action='append')
    ap.add_argument('--backing',type=int,choices=(0,),action='append')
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
