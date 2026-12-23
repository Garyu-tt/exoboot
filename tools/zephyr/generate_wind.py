#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Rasterize the pinned Lucide SVG for Nyx LVGL alpha-4 (high nibble first)."""
import argparse
import io
from pathlib import Path
import cairosvg
from PIL import Image


def generate(svg):
    image = Image.open(io.BytesIO(cairosvg.svg2png(bytestring=svg, output_width=32, output_height=32))).convert('RGBA')
    alpha = image.getchannel('A').tobytes()
    levels = [(a + 8) // 17 for a in alpha]
    packed = bytes((levels[i] << 4) | levels[i + 1] for i in range(0, len(levels), 2))
    rows = ['    ' + ', '.join(f'0x{x:02x}' for x in packed[i:i+16]) + ',' for i in range(0, len(packed), 16)]
    return ('/* Generated from Lucide wind.svg 0.456.0; see LICENSE.lucide. */\n'
            '#ifndef ZEPHYR_WIND_ALPHA4_H\n#define ZEPHYR_WIND_ALPHA4_H\n'
            '#include <stdint.h>\n#define ZEPHYR_WIND_WIDTH 32u\n#define ZEPHYR_WIND_HEIGHT 32u\n'
            'static const uint8_t zephyr_wind_alpha4[] = {\n' + '\n'.join(rows) + '\n};\n#endif\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('svg', type=Path)
    parser.add_argument('header', type=Path)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    expected = generate(args.svg.read_bytes()).encode('ascii')
    if args.check:
        if args.header.read_bytes() != expected:
            raise SystemExit('wind asset differs')
        print('wind asset reproducible')
    else:
        args.header.write_bytes(expected)
