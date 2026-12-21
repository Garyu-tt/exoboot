#!/usr/bin/env python3
"""Independent numeric check of a single pinned G12 P6 and its companion."""
import argparse
from collections import Counter
from hashlib import sha256
from itertools import product
import json
from pathlib import Path

PPM = "e3c0618681c213fdeb39683d43e9a73fa6454cd438f2b8965143165236ffcfe4"
META = "d7c33048d384ab8e046c28a68878709670f50392a5b6bc14097d0ae639728173"
HEADER = b"P6\n720 1280\n255\n"
W, H = 720, 1280
BLUE = (16, 32, 64)


def require(ok, message):
    if not ok:
        raise ValueError(message)


def sealed(path, size, digest):
    require(not path.is_symlink() and path.is_file() and path.stat().st_size == size, "file extent")
    with path.open("rb") as f:
        data = f.read(size + 1)
    require(len(data) == size and sha256(data).hexdigest() == digest, "file identity")
    return data


def decode(data, meta):
    require(data.startswith(HEADER) and len(data) == len(HEADER) + 3*W*H, "canonical P6")
    expected = dict(schema="p1-hoag-virtual-capture-v1", native_width=W, native_height=H,
                    crop=[0,0,H,W], view=[H,W], flip_y=1, rotation=0, format="P6 RGB8 top-left",
                    kind="resource", cause="flush", pixel_bytes=3*W*H, capture_uploaded_pixels=False,
                    physical_panel_observed=False, performance_measurement=False,
                    capture_source="composed-back-buffer", presentation_confirmed=True)
    require(all(type(meta.get(k)) is type(v) and meta[k] == v for k,v in expected.items()), "geometry")
    require(meta["producer"] == meta["consumer"] == meta["frame"] == meta["requested_after_frame"]+1,
            "frame sequence")
    return data[len(HEADER):]


def guest_edges(rect):
    x0,y0,x1,y1 = rect
    return [round(x0*16/9,6), (H-y1)*9/16, round(x1*16/9,6), (H-y0)*9/16]


def largest_fill(rows, x0, y0):
    """Largest axis-aligned rectangle of exact background, histogram per row."""
    heights = [0]*len(rows[0]) + [0]
    best = (0, None)
    for y,row in enumerate(rows, y0):
        for x,c in enumerate(row):
            heights[x] = heights[x]+1 if c == BLUE else 0
        stack = []
        for x,h in enumerate(heights):
            first = x
            while stack and stack[-1][1] > h:
                first,old = stack.pop()
                area = old*(x-first)
                if area > best[0]:
                    best = (area, [x0+first,y+1-old,x0+x,y+1])
            if h and (not stack or stack[-1][1] < h):
                stack.append((first,h))
    return best


def measure(raw, width, height):
    require(width > 0 and height > 0 and len(raw)==3*width*height, "RGB extent")
    l,t,r,b = width,height,0,0
    colored = bright = white = 0
    white_l,white_t,white_r,white_b = width,height,0,0
    for i,(red,green,blue) in enumerate(zip(raw[::3],raw[1::3],raw[2::3])):
        if red >= 128 and green >= 128 and blue >= 128:
            bright += 1
            if red == green == blue == 255:
                white += 1
                y,x = divmod(i,width)
                white_l,white_t = min(x,white_l),min(y,white_t)
                white_r,white_b = max(x+1,white_r),max(y+1,white_b)
        if red == green == blue:
            continue
        colored += 1
        if red < green < blue:
            y,x = divmod(i,width)
            l,t,r,b = min(l,x),min(t,y),max(r,x+1),max(b,y+1)
    require(l < r and t < b, "no blue support")
    # Include every pixel in the enclosing rectangle, even achromatic ones.
    rows = [[tuple(raw[k:k+3]) for k in range(3*(width*y+l),3*(width*y+r),3)] for y in range(t,b)]
    hist = Counter(c for row in rows for c in row)
    def total(test):
        return sum(n for rgb,n in hist.items() if test(rgb))
    fill, area = largest_fill(rows,l,t)
    return dict(native_xyxy=[l,t,r,b], pixels=(b-t)*(r-l), whole_chromatic=colored,
                whole_all_channels_ge128=bright, whole_white=white,
                whole_white_xyxy=[white_l,white_t,white_r,white_b] if white else None,
                strict_blue=total(lambda c:c[0]<c[1]<c[2]), unique_rgb=len(hist),
                rgb_min=list(map(min,zip(*hist))), rgb_max=list(map(max,zip(*hist))),
                exact_102040=hist[BLUE], above_background=total(lambda c:any(a>b for a,b in zip(c,BLUE))),
                all_channels_ge128=total(lambda c:min(c)>=128), white=hist[(255,255,255)],
                largest_flat_xyxy=area, largest_flat_pixels=fill)


def repeat_departures(raw, width, height, period=64):
    """Empirical row repeat test, no OCR or assumptions about applications."""
    require(len(raw)==3*width*height and 0 < 2*period <= height, "period range")
    bands = []
    red,green,blue = raw[::3],raw[1::3],raw[2::3]
    for y in range(height):
        i = y*width
        j = (period + y % period)*width
        xs = [x for x in range(width)
              if abs(red[i+x]-red[j+x]) > 1 or abs(green[i+x]-green[j+x]) > 1
              or abs(blue[i+x]-blue[j+x]) > 1]
        if not xs:
            continue
        if not bands or bands[-1]["xyxy"][3] != y:
            bands.append(dict(xyxy=[xs[0],y,xs[-1]+1,y+1],pixels=0))
        box = bands[-1]["xyxy"]
        box[0],box[2],box[3] = min(box[0],xs[0]),max(box[2],xs[-1]+1),y+1
        bands[-1]["pixels"] += len(xs)
    return bands


def linear_fit(raw, box):
    """Fit the four outside edges only, assuming black adjacent source pixels."""
    l,t,r,b = box
    # Pixel centers, source edge units scaled by 18 horizontally and 32 vertically.
    def weight(i, low, high, step, den):
        q = step*(2*i+1)
        return max(0, min(den, q - low*den + den//2, high*den - q + den//2))
    def candidates(first,end,limit,step,den):
        starts = [k for k in range(limit)
                  if weight(first-1,k,limit,step,den)==0 < weight(first,k,limit,step,den)]
        stops = [k for k in range(1,limit+1)
                 if weight(end,0,k,step,den)==0 < weight(end-1,0,k,step,den)]
        return [(a,z) for a,z in product(starts,stops) if a<z]
    xs = candidates(l,r,H,16,18)
    ys = candidates(H-b,H-t,W,9,32)
    rim = [(x,y) for x in range(l,r) for y in (t,b-1)]
    rim += [(x,y) for y in range(t+1,b-1) for x in (l,r-1)]
    fits = []
    for (x0,x1),(y0,y1) in product(xs,ys):
        worst = 0
        for x,y in rim:
            fraction = weight(x,x0,x1,16,18)*weight(H-1-y,y0,y1,9,32)
            offset = 3*(W*y+x)
            for i,c in enumerate(BLUE):
                code = (fraction*c + 288)//576
                worst = max(worst,abs(code-raw[offset+i]))
        fits.append(dict(guest_xyxy=[x0,y0,x1,y1],max_rgb_error=worst))
    return dict(perimeter_pixels=len(rim),integer_edge_candidates=fits)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory",type=Path)
    folder=parser.parse_args().directory
    meta=json.loads(sealed(folder/"frame.json",629,META))
    raw=decode(sealed(folder/"frame.ppm",len(HEADER)+3*W*H,PPM),meta)
    result=measure(raw,W,H)
    result.update(ppm_sha256=PPM, metadata_sha256=META, frame=meta["frame"],
                  requested_after_frame=meta["requested_after_frame"],
                  rgb_departures_from_rows_64_127_gt1=repeat_departures(raw,W,H),
                  support_guest_edges_xyxy=guest_edges(result["native_xyxy"]),
                  linear_black_neighbor_model=linear_fit(raw,result["native_xyxy"]))
    print(json.dumps(result,sort_keys=True,indent=2))


if __name__=="__main__":
    main()
