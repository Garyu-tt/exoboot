#!/usr/bin/env python3
"""Render presentation plates from attributed repository media; no UI synthesis.

Run from any directory: python3 design/public-media/render.py
Requires Python 3 and Inkscape for PNG export. SVG sources need no dependencies.
"""
from __future__ import annotations

import base64
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "docs/assets/brand"
NS = "http://www.w3.org/2000/svg"


def label(x, y, text, size=20, fill="#9DAFC3", weight=400, spacing=0):
    from html import escape
    return (f'<text x="{x}" y="{y}" font-family="DejaVu Sans,sans-serif" '
            f'font-size="{size}" font-weight="{weight}" fill="{fill}" '
            f'letter-spacing="{spacing}">{escape(text)}</text>')


def controls():
    shapes = []
    # Familiar handheld geometry drawn here; no manufacturer artwork is copied.
    for x, y in ((278, 397), (1325, 550)):
        shapes += [f'<circle cx="{x}" cy="{y}" r="44" fill="#090D13" stroke="#344050" stroke-width="2"/>',
                   f'<circle cx="{x}" cy="{y}" r="33" fill="url(#stick)" stroke="#3B485A"/>',
                   f'<circle cx="{x}" cy="{y}" r="26" fill="none" stroke="#556477" stroke-opacity=".35"/>']
    shapes.append('<path d="M264 504h28v26h26v28h-26v26h-28v-26h-26v-28h26z" fill="#10161E" stroke="#475467" stroke-width="2"/>')
    for x, y, text in ((1325, 358, "X"), (1363, 397, "A"), (1325, 436, "B"), (1287, 397, "Y")):
        shapes += [f'<circle cx="{x}" cy="{y}" r="18" fill="#111922" stroke="#445163"/>',
                   f'<text x="{x}" y="{y+5}" fill="#BAC4D0" text-anchor="middle" font-family="DejaVu Sans,sans-serif" font-size="14">{text}</text>']
    shapes += ['<path d="M282 325h21" stroke="#9DAFC3" stroke-width="4" stroke-linecap="round"/>',
               '<path d="M1287 313v20m-10-10h20" stroke="#9DAFC3" stroke-width="4" stroke-linecap="round"/>',
               '<rect x="302" y="617" width="19" height="19" rx="4" fill="#111922" stroke="#526073"/>',
               '<circle cx="1285" cy="627" r="14" fill="#111922" stroke="#526073"/>',
               '<path d="M1279 628v-7l6-5 6 5v7z" fill="none" stroke="#9DAFC3"/>']
    for x in (560, 1000):
        for i in range(5):
            shapes.append(f'<rect x="{x+i*11}" y="785" width="4" height="5" rx="2" fill="#05080C"/>')
    return ''.join(shapes)


def plate(name, screen, kind):
    is_reference = kind == "reference"
    heading = "A shared language, on the console." if is_reference else "An x86-64 shell, on Switch Lite."
    subtitle = "EXOBOOT / CONSOLE DESIGN STUDY" if is_reference else "EXOBOOT + SKRILLEX / PHYSICAL S27"
    badge = "R02 REFERENCE UI · SYNTHETIC READINGS" if is_reference else "S27 FRAMEBUFFER · GUEST UART ON HOST CONSOLE"
    detail = "Device illustration with the existing editable R02 reference screen." if is_reference else "Device illustration with the verified physical framebuffer, captured on 18 Dec 2026."
    caveat = "Console design reference; actual application captures are documented in the gallery." if is_reference else "Diagnostic Linux /init and shell. The capture is not guest GPU output or a camera photograph."
    content = f'''<svg xmlns="{NS}" xmlns:xlink="http://www.w3.org/1999/xlink" width="1600" height="960" viewBox="0 0 1600 960" role="img" aria-labelledby="title desc">
<title id="title">{'Exoboot console presentation — reference design' if is_reference else 'Skrillex physical shell — presentation composition'}</title>
<desc id="desc">{detail} {caveat}</desc>
<defs>
 <linearGradient id="body" x1="0" y1="0" x2="0" y2="1"><stop stop-color="#394758"/><stop offset=".45" stop-color="#26313E"/><stop offset="1" stop-color="#1A232F"/></linearGradient>
 <linearGradient id="stick" x1="0" y1="0" x2="0" y2="1"><stop stop-color="#323E4E"/><stop offset="1" stop-color="#18222F"/></linearGradient>
 <radialGradient id="halo"><stop stop-color="#153D50" stop-opacity=".38"/><stop offset="1" stop-color="#0A0E15" stop-opacity="0"/></radialGradient>
 <filter id="shadow" x="-.2" y="-.3" width="1.4" height="1.8"><feGaussianBlur stdDeviation="24"/></filter>
 <clipPath id="screen-clip"><rect x="375" y="303" width="850" height="478.125" rx="3"/></clipPath>
</defs>
<rect width="1600" height="960" fill="#0A0E15"/>
<ellipse cx="800" cy="560" rx="770" ry="360" fill="url(#halo)"/>
{label(96, 75, subtitle, 15, '#8DE1D3', 600, 2.4)}
{label(96, 140, heading, 42, '#E4EAF2', 600)}
<path d="M96 177h1408" stroke="#293749"/>
<ellipse cx="800" cy="772" rx="620" ry="41" fill="#000" opacity=".55" filter="url(#shadow)"/>
<rect x="200" y="263" width="1200" height="543" rx="94" fill="#05090D"/>
<rect x="198" y="253" width="1204" height="543" rx="94" fill="url(#body)" stroke="#526174" stroke-width="2"/>
<path d="M288 257h1024" fill="none" stroke="#748399" stroke-opacity=".5"/>
<rect x="345" y="280" width="910" height="513" rx="15" fill="#070B11" stroke="#121B26" stroke-width="2"/>
<g clip-path="url(#screen-clip)">{screen}</g>
{controls()}
{label(96, 858, badge, 15, '#65CFFF', 600, 1.5)}
{label(96, 897, detail, 19, '#E4EAF2')}
{label(96, 928, caveat, 15)}
</svg>'''
    dst = OUT / f"{name}.svg"
    dst.write_text(content, encoding="utf-8")
    subprocess.run(["inkscape", str(dst), "--export-type=png", "--export-width=1600",
                    f"--export-filename={dst.with_suffix('.png')}"], check=True,
                   stdout=subprocess.DEVNULL)
    print(dst.relative_to(ROOT))


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    src = ROOT / "design/public-media/upstream/exoboot-home-r02.svg"
    original = ET.parse(src).getroot()
    # Preserve the reference drawing and its title. Nested SVG is a vector viewport.
    original.set("x", "375"); original.set("y", "303")
    original.set("width", "850"); original.set("height", "478.125")
    screen = ET.tostring(original, encoding="unicode")
    plate("exoboot-device", screen, "reference")
    framebuffer = ROOT / "docs/assets/screenshots/switch-linux-s27.png"
    data = base64.b64encode(framebuffer.read_bytes()).decode("ascii")
    screen = f'<image x="375" y="303" width="850" height="478.125" preserveAspectRatio="xMidYMid meet" xlink:href="data:image/png;base64,{data}"/>'
    plate("switch-s27-device", screen, "physical")


if __name__ == "__main__":
    main()
