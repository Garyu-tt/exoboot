#!/usr/bin/env python3
"""Deterministic build-time ICO from Connect's canonical SVG. No app runtime dependency.

The deliberately small accepted subset is checked, not silently approximated:
absolute polygon M/L/H/V/Z, circles and horizontal round strokes, literal RGB,
translate + uniform scale. Each destination is rasterized directly at 8x AA.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import struct
import xml.etree.ElementTree as ET
import zlib

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "assets/connect.svg"
DEST = ROOT / "assets/connect.ico"
MANIFEST = ROOT / "assets/connect-icon.json"
SIZES = (16, 20, 24, 32, 40, 48, 64, 128, 256)
AA = 8


def color(value):
    if value in (None, "none"):
        return None
    if not re.fullmatch(r"#[0-9a-fA-F]{6}", value):
        raise ValueError("literal RGB required")
    return tuple(bytes.fromhex(value[1:]))


def path_points(text):
    tokens = re.findall(r"[MLHVZ]|[-+]?(?:\d+(?:\.\d*)?|\.\d+)", text)
    if re.sub(r"[\s,]", "", "".join(tokens)) != re.sub(r"[\s,]", "", text):
        raise ValueError("unsupported path command")
    points = []
    i = 0
    mode = None
    closed = False
    x = y = 0.0
    while i < len(tokens):
        if tokens[i] in ("M", "L", "H", "V", "Z"):
            mode = tokens[i]
            i += 1
            if mode == "Z":
                closed = True
                if i != len(tokens):
                    raise ValueError("one contour per path required")
                break
        if mode in ("M", "L"):
            x, y = float(tokens[i]), float(tokens[i+1])
            i += 2
        elif mode == "H":
            x = float(tokens[i])
            i += 1
        elif mode == "V":
            y = float(tokens[i])
            i += 1
        else:
            raise ValueError("path must start with M")
        points.append((x, y))
        if mode == "M":
            mode = "L"
    return points, closed


def shapes():
    root = ET.fromstring(SOURCE.read_bytes())
    if root.attrib.get("viewBox") != "0 0 144 144":
        raise ValueError("review the changed Connect viewBox")
    result = []

    def walk(node, parent=(1.0, 0.0, 0.0), inherited=None):
        attrs = dict(inherited or {})
        attrs.update(node.attrib)
        scale, tx, ty = parent
        own = node.attrib.get("transform")
        if own:
            match = re.fullmatch(r"translate\(([-.\d]+) ([-.\d]+)\) scale\(([-.\d]+)\)", own)
            if not match:
                raise ValueError("unsupported transform")
            dx, dy, factor = map(float, match.groups())
            tx, ty, scale = tx + scale*dx, ty + scale*dy, scale*factor
            if not math.isfinite(scale) or scale <= 0:
                raise ValueError("invalid scale")
        tag = node.tag.rsplit("}", 1)[-1]
        fill = color(attrs.get("fill"))
        stroke = color(attrs.get("stroke"))
        if tag in ("svg", "g"):
            inherited_style = {k: v for k, v in attrs.items() if k in ("fill", "stroke", "stroke-width", "stroke-linecap")}
            for child in node:
                walk(child, (scale, tx, ty), inherited_style)
        elif tag == "title":
            return
        elif tag == "path":
            points, closed = path_points(attrs["d"])
            points = [(x*scale+tx, y*scale+ty) for x, y in points]
            if fill:
                if not closed or len(points) < 3:
                    raise ValueError("filled path must be a closed polygon")
                result.append(("polygon", points, fill))
            if stroke:
                if closed or len(points) != 2 or points[0][1] != points[1][1] or attrs.get("stroke-linecap") != "round":
                    raise ValueError("only an open horizontal round connector stroke is supported")
                radius = float(attrs["stroke-width"])*scale/2
                result.append(("stroke", (*points[0], *points[1], radius), stroke))
        elif tag == "circle":
            if stroke or not fill:
                raise ValueError("filled circles required")
            result.append(("circle", (float(attrs["cx"])*scale+tx, float(attrs["cy"])*scale+ty, float(attrs["r"])*scale), fill))
        else:
            raise ValueError("unsupported SVG element: " + tag)
    walk(root)
    if len(result) != 5:
        raise ValueError("review the changed brand layer count")
    return result


def raster(size, geometry):
    side = size*AA
    canvas = bytearray(side*side*4)
    ratio = side/144

    def span(y, left, right, rgb):
        if y < 0 or y >= side:
            return
        x1 = max(0, math.ceil(left-0.5))
        x2 = min(side, math.ceil(right-0.5))
        if x2 > x1:
            at = (y*side+x1)*4
            canvas[at:at+(x2-x1)*4] = bytes((*rgb, 255))*(x2-x1)

    def circle(x, y, radius, rgb):
        x *= ratio
        y *= ratio
        radius *= ratio
        for row in range(max(0, math.floor(y-radius)), min(side, math.ceil(y+radius))):
            d = row+0.5-y
            if abs(d) <= radius:
                half = math.sqrt(max(0, radius*radius-d*d))
                span(row, x-half, x+half, rgb)

    for kind, points, rgb in geometry:
        if kind == "circle":
            circle(*points, rgb)
        elif kind == "stroke":
            x1, y1, x2, y2, radius = points
            left, right = sorted((x1*ratio, x2*ratio))
            top, bottom = (y1-radius)*ratio, (y1+radius)*ratio
            for row in range(max(0, math.ceil(top-0.5)), min(side, math.ceil(bottom-0.5))):
                span(row, left, right, rgb)
            circle(x1, y1, radius, rgb)
            circle(x2, y2, radius, rgb)
        else:
            poly = [(x*ratio, y*ratio) for x, y in points]
            for row in range(max(0, math.floor(min(y for _, y in poly))), min(side, math.ceil(max(y for _, y in poly)))):
                y = row+0.5
                intersections = []
                for (x1, y1), (x2, y2) in zip(poly, poly[1:]+poly[:1]):
                    if (y1 <= y < y2) or (y2 <= y < y1):
                        intersections.append(x1+(y-y1)*(x2-x1)/(y2-y1))
                intersections.sort()
                if len(intersections) % 2:
                    raise ValueError("invalid polygon crossings")
                for a, b in zip(intersections[::2], intersections[1::2]):
                    span(row, a, b, rgb)
    out = bytearray(size*size*4)
    for y in range(size):
        for x in range(size):
            red = green = blue = count = 0
            for sy in range(AA):
                at = ((y*AA+sy)*side+x*AA)*4
                for sx in range(AA):
                    offset = at+sx*4
                    if canvas[offset+3]:
                        red += canvas[offset]
                        green += canvas[offset+1]
                        blue += canvas[offset+2]
                        count += 1
            if count:
                at = (y*size+x)*4
                out[at:at+4] = bytes(((red+count//2)//count, (green+count//2)//count, (blue+count//2)//count, (count*255+AA*AA//2)//(AA*AA)))
    return bytes(out)


def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag+data))


def png(size, rgba):
    rows = b"".join(b"\0"+rgba[y*size*4:(y+1)*size*4] for y in range(size))
    return b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))+chunk(b"IDAT", zlib.compress(rows, 9))+chunk(b"IEND", b"")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    geometry = shapes()
    images = [png(size, raster(size, geometry)) for size in SIZES]
    offset = 6+16*len(images)
    directory = bytearray(struct.pack("<HHH", 0, 1, len(images)))
    for size, data in zip(SIZES, images):
        directory.extend(struct.pack("<BBBBHHII", size if size < 256 else 0, size if size < 256 else 0, 0, 0, 1, 32, len(data), offset))
        offset += len(data)
    icon = bytes(directory)+b"".join(images)
    manifest = (json.dumps({"source": "assets/connect.svg", "source_sha256": hashlib.sha256(SOURCE.read_bytes()).hexdigest(), "ico_sha256": hashlib.sha256(icon).hexdigest(), "sizes": SIZES, "supersampling": AA, "rgba": "straight-alpha PNG; each target directly rasterized from SVG", "upstream_geometry": "design/exoboot-vector-r01/svg/brand/exoboot.svg @ cf9ff9b9ada756b3314d289116637a037e3af9f6"}, indent=2)+"\n").encode()
    if args.check:
        if not DEST.is_file() or DEST.read_bytes() != icon or not MANIFEST.is_file() or MANIFEST.read_bytes() != manifest:
            raise SystemExit("Connect icon derivatives differ; regenerate and review")
        print("Connect icon source/derivatives match")
    else:
        DEST.write_bytes(icon)
        MANIFEST.write_bytes(manifest)
        print("Saved", DEST, len(icon), "bytes", hashlib.sha256(icon).hexdigest())


if __name__ == "__main__":
    main()
