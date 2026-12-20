#!/usr/bin/env python3
"""Compare sealed G08 coordinate reports. Never open an image or change a display."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import types

EXO = Path(__file__).resolve().parents[4]
G03 = 'docs/evidence/p1-g03-native11-physical-20261219/'
G08 = 'docs/evidence/p1-g08-native16-physical-20261220/'


def require(ok, label):
    if not ok:
        raise ValueError(label)


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def sealed(path, expected, limit=65536):
    require(not path.is_symlink() and path.is_file(), 'regular input required')
    with path.open('rb') as f:
        raw = f.read(limit+1)
    require(0 < len(raw) <= limit and sha(raw) == expected, 'wrong input or size')
    return raw


def prepared(exo, slot):
    # Apply the published substitutions in memory without writing the generated files.
    path = exo/G08/'prepare_panel.py'
    builder = types.ModuleType('g08_builder')
    builder.__file__ = str(path)
    exec(compile(sealed(path,'aafd18823872d37174f2ab3d4e706e63d36efc0df1a5f258bc140dbf41103392'),
                 str(path),'exec'),builder.__dict__)
    name, old, before, after, new = builder.INPUTS[slot]
    raw = sealed(exo/G03/name,old)
    require(raw.count(before)==1, 'substitution')
    raw = raw.replace(before,after)
    require(sha(raw)==new, 'changed G08 analyzer')
    m = types.ModuleType('g08_' + Path(name).stem)
    exec(compile(raw,name,'exec'), m.__dict__)
    return m


def analyzer(exo):
    sealed(exo/G08/'coordinates/marker_source.py',
           'ff727c358328dc12f92ba7530dd231a6de85df1ed2b1ba545764af9be13f5c6e')
    sealed(exo/'tools/p1/native-virgl-presenter.c',
           '97fc14cbf53c85d4408ff8f53bb396b62a2c1e7aa9422c1ef2083c6794a51bef')
    sealed(exo/'tools/p1/native-presenter-geometry.c',
           'c321a904f7df5f2b483acf6aed464e7f043bbf28efc23b783356446313c29976')
    sealed(exo/'tools/p1/native-output-device.c',
           '31755704c2a19267a3049e17520bdf5644f0e7b5c7748244c8149cfd003c216e')
    return prepared(exo,0)


def parse(raw):
    def pairs(items):
        require(len(dict(items)) == len(items), 'duplicate key')
        return dict(items)
    def invalid(_):
        raise ValueError('invalid number')
    return json.loads(raw, object_pairs_hook=pairs, parse_constant=invalid)


def inverse(m, code):
    return next(i for i in range(8) if m.compose(code,i)==0)


def inspect_pair(m, marker, panel):
    """Assume these two sealed reports have independent provenance review."""
    for r in (marker,panel):
        require(r['physical_panel_confirmed'] is r['guest_3d_confirmed'] is False, 'unexpected claim')
    require(marker['coordinate_check'] is True and panel['mode']=='xmessage' and
            marker['frame_sha256']==panel['frame_sha256'] and panel['source_sha256']==m.LIB_SHA,
            'different frame or source')
    photo = panel['photo']
    require(isinstance(photo,dict) and photo['result']=='candidate' and
            photo['panel_basis']=='normalized_handheld_landscape', 'no unique panel candidate')
    pins = [marker[k] for k in ('frame_sha256','interval_sha256','receipt_sha256','binding_sha256')]
    pins.append(photo['sha256'])
    require(all(re.fullmatch('[0-9a-f]{64}',s) and len(set(s))>1 for s in pins)
            and len(set(pins))==len(pins) and marker['frame_sha256']!=m.G01_SHA, 'bad report hashes')
    require(type(marker['capture_producer']) is int and marker['capture_producer']>0, 'producer')
    g = panel['glyphs']
    require(marker['marker_cells']==g['cells']==71 and marker['ink_positions']==g['ink_pixels']==980
            and marker['nonce_ink_positions']==539 and marker['anchor_order']=='glyph box TL TR BL',
            'wrong marker')
    x,y = g['text_origin']
    require(type(x) is type(y) is int and 40<=x<=562-426 and 40<=y<=182-13, 'glyph range')
    anchors = [[x,y],[x+425,y],[x,y+12]]
    source = marker['source']
    left, top, width, height = source['crop']
    tw, th = source['texture_size']
    require(all(type(i) is int for i in [left,top,width,height,tw,th,source['format']]) and
            [width,height]==[1280,720] and 0<=left<=tw-width and 0<=top<=th-height and
            max(tw,th)<=16384 and 0<source['format']<2**32 and type(source['y_0_top']) is bool and
            source['full_texture'] is (tw==width and th==height), 'source geometry')
    storage = [[left+a, th-1-top-b if source['y_0_top'] else top+b] for a,b in anchors]
    require(marker['expected_storage_indices']==storage, 'storage anchor mismatch')
    k = m.TRANSFORMS.index(marker['native_to_guest'])
    back = m.PANEL.index(m.TRANSFORMS[k])
    forward = inverse(m,back)
    require(panel['native_to_guest']==m.TRANSFORMS[k] and marker['guest_to_native']==m.PANEL[forward]
            and marker['guest_to_handheld_if_unmodified']==m.PANEL[m.compose(forward,m.PANEL.index('ccw90'))]
            and marker['matches_requested_orientation'] is (m.PANEL[forward]=='cw90'), 'P6 mapping')
    indices = [m.native_index(a,b,k)//3 for a,b in anchors]
    require(marker['guest_indices']==anchors and
            marker['expected_native_indices']==[[719-b,a] for a,b in anchors] and
            marker['measured_native_indices']==[[n%720,n//720] for n in indices], 'anchor mismatch')
    for key in ('guest_indices','expected_storage_indices','expected_native_indices','measured_native_indices'):
        require(all(type(v) is int for xy in marker[key] for v in xy), 'non-integer anchor')
    scores = photo['scores']
    require(type(scores) is dict and set(scores)==set(m.PANEL) and all(type(v) in (float,int) and -1<=v<=1 for v in
            [*scores.values(),photo['best_text'],photo['best_nonce']]) and
            type(photo['score_gap']) in (float,int) and 0<=photo['score_gap']<=2 and
            len(photo['best_offset'])==2 and all(type(v) is int and -1<=v<=1 for v in photo['best_offset']),
            'bad scores or offset')
    best,second = sorted(scores,key=scores.get,reverse=True)[:2]
    # The analyzer rounds the winning correlations and the gap independently.
    require(best==photo['guest_to_panel'] and scores[best]==min(photo['best_text'],photo['best_nonce'])
            and scores[best]>=0.55 and photo['score_gap']>=0.18
            and abs(scores[best]-scores[second]-photo['score_gap'])<=0.000011,'weak or tied marker')
    corners = photo['corners']
    require(type(corners) is list and len(corners)==8 and
            all(type(v) in (int,float) and math.isfinite(v) for v in corners),
            'corners')
    m.projector(99999,99999,corners)  # convexity only, not a check of the actual camera raster
    handheld = m.PANEL.index(best)
    downstream = m.compose(back,handheld)
    cw = m.PANEL.index('cw90')
    require(photo['native_to_panel']==m.PANEL[downstream]
            and photo['native_to_portrait_dpad_at_top']==m.PANEL[m.compose(downstream,cw)]
            and photo['guest_to_portrait_dpad_at_top']==m.PANEL[m.compose(handheld,cw)]
            and photo['guest_axis_scales']==([720/1280,1280/720] if handheld&4 else [1,1]), 'panel mapping')
    # The current 720x1280 presenter announces 1280x720 to the guest only
    # at 90 and 270. Any P6 discrepancy takes priority over option testing.
    target = inverse(m,downstream)
    options = {cw:90, m.PANEL.index('ccw90'):270}
    if forward!=cw:
        decision, angle = 'inspect_composed_buffer_first', None
    elif handheld==0:
        decision, angle = 'already_upright', None
    elif target in options:
        decision, angle = 'conditional_rotation_trial', options[target]
    else:
        decision, angle = 'inspect_output_geometry', None
    return dict(review='conditional', decision=decision, trial_degrees=angle,
                guest_to_native=m.PANEL[forward], guest_to_handheld=best,
                native_to_handheld=m.PANEL[downstream],
                normalized_guest_to_native_if_output_stable=m.PANEL[target],
                requires_reflection=target in (1,2,4,7),
                requires_different_axis_order=not bool(target&4),
                capture_producer=marker['capture_producer'], frame_sha256=marker['frame_sha256'],
                photo_p6_sha256=photo['sha256'], binding_sha256=marker['binding_sha256'],
                scene_pairing_verified_here=False, physical_panel_confirmed=False,
                guest_3d_confirmed=False, applied=False)


def main():
    p=argparse.ArgumentParser(description=__doc__,allow_abbrev=False)
    p.add_argument('--exoboot',type=Path,default=EXO)
    for name in ('marker','panel'):
        p.add_argument(name,type=Path)
        p.add_argument('--'+name+'-sha256',required=True)
    a=p.parse_args()
    try:
        report=inspect_pair(analyzer(a.exoboot),parse(sealed(a.marker,a.marker_sha256)),
                            parse(sealed(a.panel,a.panel_sha256)))
    except (OSError,ValueError,TypeError,KeyError,IndexError,RecursionError,OverflowError):
        print(json.dumps(dict(review='inconclusive',trial_degrees=None,applied=False)))
        return 2
    print(json.dumps(dict(report,marker_sha256=a.marker_sha256,panel_sha256=a.panel_sha256),indent=2))
    return 0


if __name__=='__main__':
    raise SystemExit(main())
