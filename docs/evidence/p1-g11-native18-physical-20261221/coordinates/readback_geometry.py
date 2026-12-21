#!/usr/bin/env python3
"""Join a sealed G11 collection review to the virtual marker. Local files only."""
import argparse
from datetime import datetime
import hashlib
import json
from pathlib import Path
import re
import types


HERE = Path(__file__).resolve().parent
MARKER = 'f883a50f979942ce3ad09f97ab117ff8eb5ce7da152ed64003087306a1cf877b'
ARGV = 'e934119d1462ff0e4f7a541caae6317910136855302267ab070fb413770d3264'
READER = '3b650637d067dd8368decd64138cc674b8adfdf6eff653cb0a4d0cca5424d6b6'
NATIVE18 = '9249d6026ca55a9f921cdcc647166d8ac8c8ef567ce50d311aea79c7d322a015'
NONCE_SHA256 = '049b9acbe8de680452953d543904250cd2a1b608c77d3db77cf00d9b99a4b265'
G10_END_UTC = '2026-12-21T06:10:37Z'
G10_LAST_TICK = 26522272
SAMPLE = '/run/p0/p1-stock-gpu-g11-01/sample-g11'
RUNTIME = '/run/p0/p1-native18-physical-01/linux_direct16'
BOOT = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'
VIEW = 'native-presenter view=hoag-virtual-v1 virtual=1280x720 flip_y=1 filter=linear-full-nearest-crop'
OPEN = ('native-presenter open native=720x1280 guest=1280x720 rotation=0 '
        'vendor=NVIDIA Corporation renderer=NVIDIA Tegra X1 (rev B) (nvgpu)/integrated cpu_upload=0 readback=0')
IMPORT = re.compile(r'native-presenter import resource=(\d+) texture=(\d+) '
                    r'size=(\d+)x(\d+) format=(\d+) flags=([01])', re.ASCII)
FRAME = re.compile(r'native-presenter frame=(\d+) producer=(\d+) consumer=(\d+) '
                   r'resource=(\d+) cursor=(\d+) readback=([01]) kind=(resource|cursor|clear) '
                   r'cause=(scanout|flush|cursor|disable|reset) resource_frames=(\d+) '
                   r'cursor_frames=(\d+) clear_frames=(\d+)', re.ASCII)
STATIC = {'frame.ppm': 2764816, 'frame.json': 4096, 'capture-request.txt': 1024,
          'preclient-producer.txt': 32, 'capture-status.txt': 32}
IDENTITY = ('host_boot_id', 'runner_pid', 'runner_starttime', 'start_utc')
BUILD = ('native18_sha256', 'launcher_sha256', 'argv_nul_sha256')
SOURCES = {'bind_g11_reader.py', 'check_collection.py', 'collect_g11_capture.py',
           'g11_binding.py', 'g11_templates.py', 'g11_timeline_02.py',
           'verify_g11_client_interval.py', 'verify_g11_prefix.py', 'verify_g11_readiness.py',
           'verify_g11_setup.py', 'verify_g11_xorg.py', 'verify_physical_g11.py'}


def need(condition):
    if not condition:
        raise ValueError('incompatible sealed inputs')


def digest(b):
    return hashlib.sha256(b).hexdigest()


def pin(value):
    need(type(value) is str and re.fullmatch('[a-f0-9]{64}', value)
         and len(set(value)) > 1 and value != digest(b''))
    return value


def read(path, limit):
    need(path.absolute() == path.resolve() and path.is_file()
         and not path.is_symlink() and 0 < path.stat().st_size <= limit)
    with path.open('rb') as f:
        data = f.read(limit+1)
    need(0 < len(data) <= limit)
    return data


def marker_module():
    path = HERE/'marker_source.py'
    source = read(path, 32768)
    need(digest(source) == MARKER)
    m = types.ModuleType('g11_sealed_marker')
    exec(compile(source, str(path), 'exec'), m.__dict__)
    return m


def parse(raw, expected=None):
    if expected is not None:
        need(digest(raw) == pin(expected))
    def unique(items):
        obj = dict(items)
        need(len(obj) == len(items))
        return obj
    data = json.loads(raw.decode('ascii'), object_pairs_hook=unique)
    need(type(data) is dict)
    canonical(data)
    return data


def canonical(obj):
    return json.dumps(obj, sort_keys=True, allow_nan=False).encode('ascii')


def check_fields(obj, **required):
    need(type(obj) is dict and canonical({k:obj[k] for k in required}) == canonical(required))


def number(v, minimum=1, maximum=(1 << 64)-1):
    need(type(v) is int and minimum <= v <= maximum)
    return v


def utc(s):
    need(type(s) is str and re.fullmatch(
        r'[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}(?:\.[0-9]{6})?(?:Z|\+00:00)', s))
    return datetime.fromisoformat(s.replace('Z', '+00:00'))


def bind(contract, source, cfg, review, receipt):
    need(G10_END_UTC is not None)
    check_fields(contract, schema='g11-offline-sources-v1', argv_nul_sha256=ARGV,
                 native18_sha256=NATIVE18)
    modules = contract['sources']
    need(set(contract) == {'schema','sources','observer_sha256',*BUILD}
         and type(modules) is dict and set(modules) == SOURCES
         and pin(modules['g11_binding.py']) == digest(source))
    seals = [pin(h) for h in (*modules.values(), contract['observer_sha256'],
                              *(contract[k] for k in BUILD))]
    need(len(seals) == len(set(seals)))
    need(b'G11 requires the sealed G02 image' not in source)
    # Only read the pinned assignment. No generated reader code is imported.
    nonce, = re.findall(rb"^NONCE = '([0-9a-f]{32})'$", source, re.MULTILINE)
    need(len(set(nonce)) > 1 and source.count(nonce) == 1 and digest(nonce) == NONCE_SHA256)
    pins = cfg['binding']
    check_fields(cfg, schema='p1-g11-offline-proof-v1')
    check_fields(pins, host_boot_id=BOOT, http_port=26419, **{k:contract[k] for k in BUILD})
    need(set(pins) == {*IDENTITY, *BUILD, 'http_port', 'server_pid', 'server_starttime'})
    pids = {number(i, 2, 4194303) for i in (pins['runner_pid'], pins['server_pid'], cfg['supervisor_pid'])}
    need(len(pids) == 3 and not pids.intersection({
        18722,20305,20312,20368,
        458,1787,1794,1849,13241,14339,14346,14402,31336,32224,32231,32286,
        19716,20418,20425,20483,5753,6359,6366,17631,24200,24731,24738}))
    need(G10_LAST_TICK < number(pins['runner_starttime']) <= number(pins['server_starttime']) < 1<<63)
    need(utc(pins['start_utc']) > utc(G10_END_UTC) > utc('2026-12-21T00:19:34Z'))
    pin(cfg['observer_identity_sha256'])
    owner = digest(canonical({k:cfg[k] for k in ('schema','supervisor_pid','observer_identity_sha256','binding')}))
    for stage in ('prompt', 'readiness'):
        check_fields(cfg['anchors'][stage], stage=stage, owner_sha256=owner)
        pin(cfg['anchors'][stage]['snapshot_sha256'])
    binding = digest((json.dumps(pins, sort_keys=True, indent=2)+'\n').encode('ascii'))
    check_fields(review, verified=True, phase='collected', publication_hashes_checked=True,
                 owner_sha256=owner, binding_sha256=binding, snapshot_atomic=False,
                 authenticated_xdpyinfo_status=0, xmessage_supervisor_dispatched=True,
                 xmessage_execution_verified=False, live_owner_checked=False,
                 visual_content_reviewed=False, physical_panel_observed=False, guest_3d_confirmed=False)
    check_fields(receipt, schema='g11-capture-collection-v1', reader_sha256=READER, sample=SAMPLE,
                 runtime=RUNTIME, binding=pins, binding_sha256=binding, snapshot_atomic=False,
                 live_owner_checked_here=False, publication_hashes_checked=True,
                 static_capture_reread_equal=True, stored_identity_reread_equal=True,
                 identity={k:pins[k] for k in IDENTITY})
    for kind in ('runner', 'serial'):
        entry = receipt['private_source_hashes'][kind+'.log']
        need(pin(review[kind+'_sha256']) == entry['sha256'])
        number(entry['bytes'])
    need(number(review['runtime_through_capture']['samples_checked']) ==
         number(review['cache_through_capture']['pairs']))
    return nonce.decode('ascii')


def guest_and_files(review, receipt, files, nonce):
    need(set(files) == set(STATIC))
    manifest = {k:dict(bytes=len(v), sha256=digest(v)) for k,v in files.items()}
    check_fields(receipt, files=manifest)
    v, pins = receipt['validation'], receipt['binding']
    need(digest(canonical(v)) == review['validation_sha256'])
    need(files['capture-status.txt'] == b'0\n' and files['capture-request.txt'] ==
         (f'nonce={nonce}\npid={pins["runner_pid"]}\nstarttime={pins["runner_starttime"]}\n'
          f'signal=SIGUSR2\nbinding_sha256={receipt["binding_sha256"]}\n').encode('ascii'))
    need(files['preclient-producer.txt'] == f'{number(review["preclient_producer"])}\n'.encode())
    need(review['ppm_sha256'] == manifest['frame.ppm']['sha256'])
    check_fields(v, frame=parse(files['frame.json']), ppm_sha256=review['ppm_sha256'],
                 guest_markers_verified=True, preclient_producer=review['preclient_producer'],
                 visual_content_reviewed=False, physical_panel_observed=False,
                 guest_3d_acceleration_verified=False, pixel_digest_supplied_by_presenter=False)
    display, vt = number(review['display'], 0, 65535), number(review['vt'], 2, 63)
    g = v['guest']
    check_fields(g, display=display, vt=vt, xdpyinfo_status=0, xorg_help_status=0,
                 guest_manifest_checks=2, xmessage_supervisor_dispatched=True,
                 xmessage_execution_verified=False)
    root = '/run/p1-g02-original-xorg-01'
    x11 = root+'/root/run/g02-x11-01'
    expected = [f'G02_GUEST_READINESS_BEGIN nonce={nonce} records={root}',
                f'G02_GUEST_READINESS_COMPLETE nonce={nonce} records={root} server_started=false '
                'frame_claimed=false original_root_writable=false', 'G11_XORG_SEALED',
                f'G02_XORG_START_DISPATCHED nonce={nonce} records={x11} ready=false frame_claimed=false',
                f'G02_STATUS_READY nonce={nonce}',
                f'G02_XORG_CLIENT_DISPATCHED nonce={nonce} display=:{display} vt={vt} '
                f'authenticated_xdpyinfo=0 records={x11}/clients-01 frame_claimed=false']
    # Original G02_XORG_HELP_* records are part of the upstream verified help
    # transcript. Keep their place while selecting only the per-run seals.
    need([s for s in g['markers'] if 'nonce=' in s or re.match(r'^G(?!02_)[0-9]+_XORG_',s)] == expected)
    return v


def frame_line(text, readback):
    match = FRAME.fullmatch(text)
    need(match)
    vals = [int(x) for x in match.group(1,2,3,4,5,6,9,10,11)]
    frame, prod, cons, rid, cursor, seen, res, cursors, clears = vals
    kind, cause = match.group(7,8)
    need(seen == readback and 0 < frame <= prod <= cons < 1<<64 and
         max(rid,cursor)<1<<32 and res+cursors+clears == frame)
    if kind=='resource':
        need(cause in ('flush','scanout') and rid and res)
    elif kind=='cursor':
        need(cause=='cursor' and cursors)
    else:
        need(cause in ('disable','reset') and rid==0 and clears)
    return dict(frame=frame, producer=prod, consumer=cons, resource_id=rid,
                cursor_resource_id=cursor, kind=kind, cause=cause,
                resource_frames=res, cursor_frames=cursors, clear_frames=clears)


def monotonic(value):
    need(type(value) is list and len(value)==2)
    return number(value[0],0,(1<<63)-1),number(value[1],0,999999999)


def geometry(v, review, pins):
    f, p = v['frame'], v['presenter']
    check_fields(f, schema='p1-hoag-virtual-capture-v1', view=[1280,720], flip_y=1, rotation=0,
                 native_width=720, native_height=1280, kind='resource', presentation_confirmed=True,
                 format='P6 RGB8 top-left', capture_source='composed-back-buffer', pixel_bytes=2764800,
                 physical_panel_observed=False, performance_measurement=False, capture_uploaded_pixels=False)
    need(f['cause'] in ('flush','scanout'))
    need(monotonic(f['request_seen_monotonic']) <= monotonic(f['confirmed_monotonic']))
    need(set(p)=={'view','open','configured','requested','complete','baseline','capture','import'})
    check_fields(p, view=VIEW, open=OPEN,
                 configured=('native-presenter capture=configured trigger=SIGUSR2 '
                             f'pid={pins["runner_pid"]} rgba_bytes=3686400 '
                             'physical_panel_observed=false performance_measurement=false'),
                 requested=f'native-presenter capture=requested after_frame={f["requested_after_frame"]}',
                 complete=('native-presenter capture=complete frame={frame} resource={resource_id} '
                           'producer={producer} consumer={consumer} files=frame.ppm,frame.json '
                           'physical_panel_observed=false performance_measurement=false').format(**f))
    m = IMPORT.fullmatch(p['import'])
    need(m)
    rid, tex, tw, th, fmt, flags = map(int, m.groups())
    need(0 < rid < 1<<32 and 0 < tex < 1<<32 and 0 < fmt < 1<<32)
    check_fields(f, resource_id=rid, texture_id=tex)
    o = review['observations']
    order = ('ready','clients','boundary','resource')
    need(set(o) == set(order) and len({pin(o[k]['snapshot_sha256']) for k in order}) == 4)
    times = [utc(o[k]['observed_utc']) for k in order]
    need(utc(pins['start_utc']) <= times[0] < times[1] < times[2] < times[3])
    ready, bound, resource = (o[k] for k in ('ready','boundary','resource'))
    baseline, capture = frame_line(p['baseline'],0), frame_line(p['capture'],1)
    need(capture['kind']=='resource')
    for k in ('producer','frame','resource_frames'):
        check_fields(ready, **{k:baseline[k]})
        check_fields(bound, **{k:baseline[k]})
    last = number(ready['last_resource_producer'],0)
    need(last == number(bound['last_resource_producer'],0) <= baseline['producer'])
    need((last==baseline['producer']) == (baseline['kind']=='resource') and
         bool(last)==bool(baseline['resource_frames']))
    need(baseline['producer']==number(review['preclient_producer']) < number(f['producer'])
         <= number(resource['last_resource_producer']) <= number(resource['producer']))
    need(baseline['frame']==number(f['requested_after_frame']) < number(f['frame'])
         <= number(resource['frame']))
    need(baseline['resource_frames']+1==number(f['resource_frame'])<=number(resource['resource_frames']))
    need(capture['cursor_frames'] >= baseline['cursor_frames'] and
         capture['clear_frames'] >= baseline['clear_frames'])
    need(resource['frame']-f['frame'] >= resource['resource_frames']-f['resource_frame'])
    need((resource['frame']==f['frame']) == (resource['producer']==f['producer']))
    need(resource['producer']-f['producer'] >= resource['frame']-f['frame'])
    need(f['producer']-baseline['producer'] >= f['frame']-baseline['frame'])
    need((resource['last_resource_producer']==f['producer']) ==
         (resource['resource_frames']==f['resource_frame']))
    check_fields(resource, capture_frame=f['frame'], capture_resource_id=f['resource_id'],
                 capture_resource_frame=f['resource_frame'], capture_producer=f['producer'],
                 capture_consumer=f['consumer'], requested_after_frame=f['requested_after_frame'])
    check_fields(review, requested_after_frame=f['requested_after_frame'], capture_producer=f['producer'])
    check_fields(f, resource_frame=capture['resource_frames'],
                 **{k:capture[k] for k in ('frame','producer','consumer','resource_id',
                                           'cursor_resource_id','kind','cause')})
    return dict(texture=(tw,th), crop=f['crop'], flags=flags, expected='wide-y')


def verify(contract, contract_sha256, binding_source, config, config_sha256,
           review, review_sha256, collected, font):
    need(G10_END_UTC is not None)
    r = parse(read(review, 65536), review_sha256)
    cfg = parse(read(config, 16384), config_sha256)
    c = parse(read(contract, 65536), contract_sha256)
    receipt = parse(read(collected/'receipt.json', 65536), pin(r['receipt_sha256']))
    nonce = bind(c, read(binding_source, 65536), cfg, r, receipt)
    data = {n:read(collected/n, limit) for n,limit in STATIC.items()}
    v = guest_and_files(r, receipt, data, nonce)
    options = geometry(v, r, cfg['binding'])
    result = marker_module().analyze(data['frame.ppm'], read(font,182152), nonce, **options)
    return dict(schema='g11-bound-geometry-v1', contract_sha256=contract_sha256,
                config_sha256=config_sha256, review_sha256=review_sha256,
                receipt_sha256=r['receipt_sha256'], owner_sha256=r['owner_sha256'],
                binding_sha256=r['binding_sha256'], validation_sha256=r['validation_sha256'],
                frame_sha256=r['ppm_sha256'], capture_producer=r['capture_producer'],
                sealed_collection_linked=True, geometry=result,
                verified=result['result']=='matched', physical_panel_confirmed=False,
                guest_3d_confirmed=False)


def main():
    ap = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for name in ('contract','config','review','binding-source','collected','font'):
        ap.add_argument('--'+name, required=True, type=Path)
    for name in ('contract','config','review'):
        ap.add_argument('--'+name+'-sha256', required=True)
    try:
        result = verify(**vars(ap.parse_args()))
    except (ValueError, KeyError, TypeError, OSError, IndexError, RecursionError, OverflowError):
        print(json.dumps(dict(verified=False, sealed_collection_linked=False)))
        return 2
    print(json.dumps(result, indent=2, sort_keys=True))
    return {'matched':0, 'different_orientation':3}.get(result['geometry']['result'], 2)


if __name__ == '__main__':
    raise SystemExit(main())
