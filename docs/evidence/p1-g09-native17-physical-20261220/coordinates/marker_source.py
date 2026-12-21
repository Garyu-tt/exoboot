"""Offline geometry cross-check after independent G09 collector validation."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import os
import types
from source_check import checked

ROOT = Path(__file__).resolve().parent
PANEL_SHA = '4aefee7989b3cdd1e1d8d5dd630ba4da6ec8a62bdfd9735df9ce9827763fa4b9'
ARGV = 'bac97dca6cb8c794d19de614dfc645162689d93c29bb37a74ef52d188b313d93'
IMPORT = re.compile(r'native-presenter import resource=([0-9]+) texture=([0-9]+) '
                    r'size=([0-9]+)x([0-9]+) format=([0-9]+) flags=([0-9]+)')


def analyzer():
    path = Path(os.environ['G09_ANALYZER'])
    module = types.ModuleType('reviewed_g09_panel')
    exec(compile(checked(path, PANEL_SHA), str(path), 'exec'), module.__dict__)
    return module


def require(value):
    if not value:
        raise ValueError('incompatible capture or source geometry')


def read(path, limit):
    require(not path.is_symlink() and path.is_file() and 0 < path.stat().st_size <= limit)
    with path.open('rb') as f:
        data = f.read(limit+1)
    require(0 < len(data) <= limit)
    return data


def pairs(items):
    result = dict(items)
    require(len(items) == len(result))
    return result


def digest(blob):
    return hashlib.sha256(blob).hexdigest()


def interval_report(raw, seal):
    """Require the independently recorded digest of the verifier's exact CLI output."""
    require(digest(raw) == seal)
    report = json.loads(raw, object_pairs_hook=pairs)
    require(report['verified'] is True and report['phase'] == 'collected'
            and report['publication_hashes_checked'] is True)
    require(type(report.get('receipt_sha256')) is str and
            re.fullmatch('[a-f0-9]{64}', report['receipt_sha256']))
    samples = report['runtime_through_capture']['samples_checked']
    count = report['cache_through_capture']['pairs']
    require(type(samples) is int and type(count) is int and samples == count > 0
            and type(report['authenticated_xdpyinfo_status']) is int
            and report['authenticated_xdpyinfo_status'] == 0
            and report['xmessage_supervisor_dispatched'] is True
            and report['xmessage_execution_verified'] is False)
    return report


def link(receipt, report, sha):
    """Bind the selected import and metadata to the replay of the four observations."""
    pins = receipt['binding']
    identity = {k:pins[k] for k in ('host_boot_id', 'runner_pid', 'runner_starttime', 'start_utc')}
    canonical = (json.dumps(pins, sort_keys=True, indent=2, allow_nan=False)+'\n').encode('ascii')
    require(digest(canonical) == receipt['binding_sha256'] == report['binding_sha256']
            and json.dumps(receipt['identity'],sort_keys=True) == json.dumps(identity,sort_keys=True)
            and receipt['snapshot_atomic'] is False and receipt['live_owner_checked_here'] is False)
    v = receipt['validation']
    require(digest(json.dumps(v, sort_keys=True, allow_nan=False).encode()) ==
            report['validation_sha256'] and v['ppm_sha256'] == report['ppm_sha256'] == sha)
    frame = v['frame']
    observations = report['observations']
    require(set(observations) == {'ready', 'clients', 'boundary', 'resource'})
    resource = observations['resource']
    def positive(*values):
        require(all(type(x) is int and 0 < x < 1<<64 for x in values))
        return values
    ready, boundary, changed, last, producer = positive(
        observations['ready']['producer'], observations['boundary']['producer'],
        resource['last_resource_producer'], resource['producer'], frame['producer'])
    observed, requested, captured = positive(resource['frame'], frame['requested_after_frame'],
                                             frame['frame'])
    require(ready <= boundary < changed <= last < producer and observed <= requested < captured)
    for key, value in (('preclient_producer', ready), ('capture_producer', producer),
                       ('requested_after_frame', requested)):
        require(type(report[key]) is int and report[key] == value)
    require(type(v['preclient_producer']) is int and v['preclient_producer'] == ready)


def selection(receipt, sha):
    """Only join compatible G09 records. Provenance still depends on the collector."""
    require(receipt['schema'] == 'g09-capture-collection-v1'
            and receipt['sample'] == '/run/p0/p1-stock-gpu-g09-01/sample-g09'
            and receipt['runtime'] == '/run/p0/p1-native17-physical-01/linux_direct16'
            and receipt['binding']['argv_nul_sha256'] == ARGV
            and type(receipt['binding']['http_port']) is int and receipt['binding']['http_port'] == 26417
            and receipt['publication_hashes_checked'] is True
            and receipt['static_capture_reread_equal'] is True
            and receipt['stored_identity_reread_equal'] is True)
    validation = receipt['validation']
    require(receipt['files']['frame.ppm'] == dict(bytes=2764816, sha256=sha)
            and validation['ppm_sha256'] == sha and validation['guest_markers_verified'] is True)
    frame = validation['frame']
    require(frame['capture_source'] == 'composed-back-buffer'
            and frame['format'] == 'P6 RGB8 top-left' and frame['presentation_confirmed'] is True
            and all(type(frame[k]) is int for k in ('native_width', 'native_height', 'rotation'))
            and (frame['native_width'], frame['native_height'], frame['rotation']) == (720, 1280, 90))
    match = IMPORT.fullmatch(validation['presenter']['import'])
    require(match)
    rid, tex, width, height, fmt, flags = map(int, match.groups())
    require(all(type(frame[k]) is int for k in ('resource_id', 'texture_id'))
            and (rid, tex) == (frame['resource_id'], frame['texture_id'])
            and all(0 < x < 2**32 for x in (rid, tex, fmt)) and flags in (0, 1)
            and 0 < width <= 16384 and 0 < height <= 16384)
    crop = frame['crop']
    require(type(crop) is list and len(crop) == 4 and all(type(x) is int and x >= 0 for x in crop))
    x, y, w, h = crop
    # Offsets are legal. Respect the source pitch and absolute texture height.
    require((w, h) == (1280, 720) and x+w <= width and y+h <= height)
    return dict(texture_size=[width, height], crop=crop, y_0_top=bool(flags),
                format=fmt, full_texture=crop == [0, 0, width, height])


def texel(selected, x, y):
    left, top, w, h = selected['crop']
    require(0 <= x < w and 0 <= y < h)
    t = top+y
    return left+x, selected['texture_size'][1]-1-t if selected['y_0_top'] else t


def classify(m, native):
    # The analyzer names the inverse transform, native P6 -> logical guest.
    inverse = m.PANEL.index(m.TRANSFORMS[native])
    forward = next(i for i in range(8) if m.compose(i, inverse) == 0)
    return dict(native_to_guest=m.PANEL[inverse], guest_to_native=m.PANEL[forward],
                matches_requested_orientation=(forward == m.PANEL.index('cw90')),
                guest_to_handheld_if_unmodified=m.PANEL[m.compose(forward, m.PANEL.index('ccw90'))])


def check_files(receipt_path, ppm_path, stock_font_library, interval, interval_sha256):
    report = interval_report(read(interval, 65536), interval_sha256)
    raw = read(receipt_path, 65536)
    require(digest(raw) == report['receipt_sha256'])
    receipt = json.loads(raw, object_pairs_hook=pairs)
    ppm = read(ppm_path, 2764816)
    sha = digest(ppm)
    link(receipt, report, sha)
    selected = selection(receipt, sha)
    m = analyzer()
    w, h, rgb = m.ppm(ppm)
    require((w,h) == (720,1280))
    native, rows, info = m.x_check(rgb, m.glyphs(read(stock_font_library, 1 << 20), False))
    require(info['cells'] == 71 and info['ink_pixels'] == 993)
    require(sum(sum(row[start:]) for _,_,row,_,start in rows) == 552)
    x, y = info['text_origin']
    anchors = [(x,y), (x+425,y), (x,y+12)]
    return dict(coordinate_check=True, frame_sha256=sha, source=selected, **classify(m,native),
                interval_sha256=interval_sha256, receipt_sha256=digest(raw),
                binding_sha256=report['binding_sha256'], capture_producer=report['capture_producer'],
                marker_cells=info['cells'], ink_positions=info['ink_pixels'],
                nonce_ink_positions=sum(sum(row[start:]) for _,_,row,_,start in rows),
                anchor_order='glyph box TL TR BL', guest_indices=anchors,
                expected_storage_indices=[texel(selected, a,b) for a,b in anchors],
                expected_native_indices=[(719-b,a) for a,b in anchors],
                measured_native_indices=[(m.native_index(a,b,native)//3 % 720,
                                          m.native_index(a,b,native)//2160) for a,b in anchors],
                physical_panel_confirmed=False, guest_3d_confirmed=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for name in ('receipt', 'ppm', 'stock_font_library'):
        parser.add_argument(name, type=Path)
    parser.add_argument('--interval', type=Path, required=True)
    parser.add_argument('--interval-sha256', required=True)
    args = parser.parse_args()
    try:
        report = check_files(args.receipt, args.ppm, args.stock_font_library,
                             args.interval, args.interval_sha256)
    except (OSError, ValueError, TypeError, KeyError, IndexError, RecursionError):
        print(json.dumps(dict(coordinate_check=False, physical_panel_confirmed=False)))
        return 2
    print(json.dumps(report, indent=2))
    return 0 if report['matches_requested_orientation'] else 3


if __name__ == '__main__':
    raise SystemExit(main())
