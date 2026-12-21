"""Offline geometry cross-check after independent G06 collector validation."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import os
import types
from source_check import checked

ROOT = Path(__file__).resolve().parent
PANEL_SHA = '26a6a4f316b387fbaec707ce7fb6dd731f7ff830a1d680a6896881e6ed24b3f0'
ARGV = '186baaf276595883b63100c54bd0cad92c876f4c1a38c79781482626ba1241d3'
IMPORT = re.compile(r'native-presenter import resource=([0-9]+) texture=([0-9]+) '
                    r'size=([0-9]+)x([0-9]+) format=([0-9]+) flags=([0-9]+)')


def analyzer():
    path = Path(os.environ['G06_ANALYZER'])
    module = types.ModuleType('reviewed_g06_panel')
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


def selection(receipt, sha):
    """Only join compatible G06 records. Provenance still depends on the collector."""
    require(receipt['schema'] == 'g06-capture-collection-v1'
            and receipt['sample'] == '/run/p0/p1-stock-gpu-g06-01/sample-g06'
            and receipt['runtime'] == '/run/p0/p1-native14-physical-01/linux_direct16'
            and receipt['binding']['argv_nul_sha256'] == ARGV
            and receipt['binding']['http_port'] == 26414
            and receipt['publication_hashes_checked'] is True
            and receipt['static_capture_reread_equal'] is True
            and receipt['stored_identity_reread_equal'] is True)
    validation = receipt['validation']
    require(receipt['files']['frame.ppm'] == dict(bytes=2764816, sha256=sha)
            and validation['ppm_sha256'] == sha and validation['guest_markers_verified'] is True)
    frame = validation['frame']
    require(frame['capture_source'] == 'composed-back-buffer'
            and frame['format'] == 'P6 RGB8 top-left' and frame['presentation_confirmed'] is True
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


def check_files(receipt_path, ppm_path, font_path):
    receipt = json.loads(read(receipt_path, 65536), object_pairs_hook=pairs)
    ppm = read(ppm_path, 2764816)
    sha = hashlib.sha256(ppm).hexdigest()
    selected = selection(receipt, sha)
    m = analyzer()
    w, h, rgb = m.ppm(ppm)
    require((w,h) == (720,1280))
    native, rows, info = m.x_check(rgb, m.glyphs(read(font_path, 1 << 20), False))
    require(info['cells'] == 71 and info['ink_pixels'] == 972)
    require(sum(sum(row[start:]) for _,_,row,_,start in rows) == 531)
    x, y = info['text_origin']
    anchors = [(x,y), (x+425,y), (x,y+12)]
    return dict(coordinate_check=True, frame_sha256=sha, source=selected, **classify(m,native),
                marker_cells=info['cells'], ink_positions=info['ink_pixels'],
                nonce_ink_positions=sum(sum(row[start:]) for _,_,row,_,start in rows),
                anchor_order='glyph box TL TR BL', guest_indices=anchors,
                expected_storage_indices=[texel(selected, a,b) for a,b in anchors],
                expected_native_indices=[(719-b,a) for a,b in anchors],
                measured_native_indices=[(m.native_index(a,b,native)//3 % 720,
                                          m.native_index(a,b,native)//2160) for a,b in anchors],
                physical_panel_confirmed=False, guest_3d_confirmed=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('receipt', 'ppm', 'stock_font_library'):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    try:
        report = check_files(args.receipt, args.ppm, args.stock_font_library)
    except (OSError, ValueError, TypeError, KeyError, IndexError, RecursionError):
        print(json.dumps(dict(coordinate_check=False, physical_panel_confirmed=False)))
        return 2
    print(json.dumps(report, indent=2))
    return 0 if report['matches_requested_orientation'] else 3


if __name__ == '__main__':
    raise SystemExit(main())
