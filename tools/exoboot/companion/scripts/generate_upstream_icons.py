#!/usr/bin/env python3
"""Extract genuine Exoboot/Nyx alpha masks; never synthesize missing glyphs.

Linux build tooling only. The shipped Windows application uses constexpr C++
arrays and has no Python, font-engine, or resource-pack runtime dependency.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import tempfile
import zlib


ROOT = Path(__file__).resolve().parent.parent
UPSTREAM = ROOT / "resources" / "upstream"
SOURCE_MANIFEST = UPSTREAM / "SOURCE_MANIFEST.json"
FIRMWARE_COMMIT = "fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781"
LATEST_UI_MANIFEST = UPSTREAM / "LATEST_UI_MANIFEST.json"
LATEST_UI_COMMIT = "46b741f4f51efd6525c22e1aa53caa2538a34815"
MENU_SOURCE = "nyx/nyx_gui/frontend/widgets/menu_icons.h"
ROUTE_SOURCE = "nyx/nyx_gui/frontend/registry/root_routes.h"
FONT_SOURCE = "bdk/libs/lvgl/lv_fonts/hekate_symbol_30.c"
SYMBOL_SOURCE = "bdk/libs/lvgl/lv_misc/lv_symbol_def.h"
FONT_CONFIG = "bdk/libs/lv_conf.h"
LOGO_SOURCE = "bootloader/gfx/logos.c"
THEME_SOURCE = "bdk/exo_ui_theme.h"
ICON_SIZES = (16, 24, 32, 48, 64, 128, 256)

# Companion's explicit semantic choices from existing assets. The upstream
# older baseline sidebar is text-only; the newer UI's exact route masks are
# appended below, using a separate pinned provenance record.
# Order must match companion::assets::Icon in upstream_icons.hpp.
MAPPING = (
    ("Overview", "bitmap", "nyx/resources/icon_switch.bmp"),
    ("Connection", "symbol", "USB"),
    ("Meapi", "symbol", "FILE_CODE"),
    ("Ipmi", "symbol", "CAMERA"),
    ("Update", "symbol", "DOWNLOAD"),
    ("Key", "symbol", "KEY"),
    ("Boot", "bitmap", "nyx/resources/icon_payload.bmp"),
    ("Files", "symbol", "DIRECTORY"),
    ("Diagnostics", "symbol", "TEMPERATURE"),
    ("Modules", "symbol", "MODULES"),
    ("Notifications", "symbol", "HINT"),
    ("Settings", "symbol", "SETTINGS"),
    ("System", "symbol", "HOME"),
    ("Platform", "symbol", "CHIP"),
    ("Administration", "symbol", "TOOLS"),
    ("Companion", "symbol", "INFO"),
    ("Back", "symbol", "LEFT"),
    ("Brand", "logo", LOGO_SOURCE),
    ("Charge", "symbol", "CHARGE"),
    ("StorageSd", "symbol", "SD"),
)

# Preserve the actual EXO_PAGE_* / EXO_ROOT_* indices 0..16. These masks come
# from the newer UI branch, whose navigation is shared with the interface core.
MENU_MAPPING = (
    ("MenuAbout", "EXO_PAGE_ABOUT", "about"),
    ("MenuBootManager", "EXO_PAGE_BOOT", "boot-manager"),
    ("MenuStorage", "EXO_PAGE_TOOLS", "storage"),
    ("MenuHardware", "EXO_PAGE_HARDWARE", "hardware"),
    ("MenuSetup", "EXO_PAGE_SETUP", "setup"),
    ("MenuVirtual", "EXO_PAGE_VIRTUAL", "virtual"),
    ("MenuUsb", "EXO_PAGE_USB", "usb"),
    ("MenuRemote", "EXO_PAGE_MANAGEMENT", "remote"),
    ("MenuMaintenance", "EXO_PAGE_MAINTENANCE", "maintenance"),
    ("MenuDiagnostics", "EXO_PAGE_DIAGNOSTICS", "diagnostics"),
    ("MenuSecurity", "EXO_PAGE_SECURITY", "security"),
    ("MenuPower", "EXO_PAGE_POWER", "power"),
    ("MenuHome", "EXO_ROOT_HOME", "home"),
    ("MenuBoot", "EXO_ROOT_BOOT", "boot"),
    ("MenuDevice", "EXO_ROOT_DEVICE", "device"),
    ("MenuConnections", "EXO_ROOT_CONNECTIONS", "connections"),
    ("MenuSettings", "EXO_ROOT_SETTINGS", "settings"),
)


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def verified_source(name: str, manifest: dict) -> bytes:
    entry = manifest["files"].get(name)
    if not entry:
        raise ValueError(f"Source is not in the pinned manifest: {name}")
    data = (UPSTREAM / name).read_bytes()
    if len(data) != entry["bytes"] or sha256(data) != entry["sha256"]:
        raise ValueError(f"Source bytes differ from the pinned firmware: {name}")
    return data


def read_menu_icons() -> list[tuple[str, str, str, bytes]]:
    manifest = json.loads(LATEST_UI_MANIFEST.read_text(encoding="utf-8"))
    if manifest.get("commit") != LATEST_UI_COMMIT:
        raise ValueError("Latest UI source pin changed; review route/icon indices")
    sources = {}
    for name, record in manifest["files"].items():
        data = (UPSTREAM / "latest_ui" / name).read_bytes()
        if len(data) != record["bytes"] or sha256(data) != record["sha256"]:
            raise ValueError(f"Latest UI source bytes changed: {name}")
        sources[name] = data.decode("utf-8")
    text = sources[MENU_SOURCE]
    if not re.search(r"#define\s+EXO_ICON_SIZE\s+24u", text) or not re.search(r"#define\s+EXO_ICON_BYTES\s+288u", text):
        raise ValueError("Unexpected original menu icon geometry")
    route_enum = re.search(r"enum\s*\{(.*?)EXO_PAGE_COUNT\s*\}", sources[ROUTE_SOURCE], re.S)
    if not route_enum or re.findall(r"\bEXO_(?:PAGE|ROOT)_\w+", route_enum.group(1)) != [item[1] for item in MENU_MAPPING]:
        raise ValueError("Original route IDs changed; no implicit index remapping")
    found = re.findall(r'\[(EXO_(?:PAGE|ROOT)_\w+)\]\s*=\s*\{"([\w-]+)",\s*\{([^}]+)\}\}', text)
    if len(found) != len(MENU_MAPPING) or len({item[0] for item in found}) != len(found):
        raise ValueError("Expected exactly seventeen unique upstream route masks")
    entries = {route: (key, body) for route, key, body in found}
    result = []
    for name, route, key in MENU_MAPPING:
        actual_key, body = entries[route]
        if actual_key != key or re.sub(r"0x[0-9a-fA-F]{2}|[\s,]", "", body):
            raise ValueError(f"Unexpected original route mask syntax: {route}")
        packed = bytes(int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]{2})", body))
        if len(packed) != 288:
            raise ValueError(f"Truncated original route mask: {route}")
        # Native source specifies high nibble first. Expanding coverage by 17
        # preserves the exact sixteen levels without rerasterizing SVG paths.
        alpha = bytes(coverage for value in packed for coverage in ((value >> 4) * 17, (value & 15) * 17))
        if not any(alpha) or all(value == 255 for value in alpha):
            raise ValueError(f"Missing original route alpha: {route}")
        result.append((name, route, key, alpha))
    return result


def read_font(manifest: dict) -> tuple[int, int, list[tuple[int, int]], dict[str, int]]:
    config = verified_source(FONT_CONFIG, manifest).decode("utf-8")
    if not re.search(r"^#define\s+LV_FONT_QUALITY\s+8\s*$", config, re.M):
        raise ValueError("The verified firmware must select its 8-bpp symbol resources")
    text = verified_source(FONT_SOURCE, manifest).decode("utf-8")
    table = re.search(r"#elif\s+USE_HEKATE_SYMBOL_30\s*==\s*8\s*(.*?)#endif", text, re.S)
    if not table:
        raise ValueError("Could not locate the original 8-bpp symbol table")
    entries = [(int(width), int(offset)) for width, offset in re.findall(
        r"\{\s*\.w_px\s*=\s*(\d+),\s*\.glyph_index\s*=\s*(\d+)\s*\}", table.group(1))]
    height_match = re.search(r"\.h_px\s*=\s*(\d+)", text)
    base_match = re.search(
        r"\.glyph_bitmap\s*=\s*\(const uint8_t \*\)\(NYX_RES_ADDR\s*\+\s*(0x[0-9A-Fa-f]+)\)", text)
    count_match = re.search(r"\.glyph_cnt\s*=\s*(\d+)", text)
    if not height_match or not base_match or not count_match:
        raise ValueError("The original resource layout was not recognized")
    height, base = int(height_match.group(1)), int(base_match.group(1), 16)
    if height != 30 or len(entries) != int(count_match.group(1)) or len(entries) != 50:
        raise ValueError("Unexpected symbol font geometry/count; review the upstream change")
    end = 0
    for width, offset in entries:
        if not 0 < width <= 128 or offset != end:
            raise ValueError("Symbol records are not the expected tightly packed 8-bpp layout")
        end = offset + width * height
    definitions = verified_source(SYMBOL_SOURCE, manifest).decode("utf-8")
    non_utf8 = re.search(r"#if\s+LV_TXT_UTF8\s*==\s*0\s*(.*?)#else", definitions, re.S)
    if not non_utf8:
        raise ValueError("Could not locate the original symbol-to-glyph mapping")
    first = re.search(r"#define\s+LV_SYMBOL_GLYPH_FIRST\s+(0x[0-9A-Fa-f]+)", non_utf8.group(1))
    if not first:
        raise ValueError("Missing first glyph code")
    first_code = int(first.group(1), 16)
    symbols = {name: int(code, 16) - first_code for name, code in re.findall(
        r"#define\s+SYMBOL_(\w+)\s+_SYMBOL_VALUE1\(([0-9A-Fa-f]+)\)", non_utf8.group(1))}
    return height, base, entries, symbols


def bitmap_alpha(data: bytes) -> tuple[int, int, bytes]:
    # These actual Nyx BI_RGB files keep alpha in the fourth byte despite the
    # legacy BMP header. Generic BMP decoders may discard it; preserve it here.
    if len(data) < 54 or data[:2] != b"BM":
        raise ValueError("Invalid upstream bitmap header")
    offset, dib = struct.unpack_from("<II", data, 10)
    width, signed_height, planes, bits, compression = struct.unpack_from("<iiHHI", data, 18)
    height = abs(signed_height)
    if dib < 40 or width != 192 or height != 192 or planes != 1 or bits != 32 or compression != 0:
        raise ValueError("Unexpected upstream bitmap format")
    stride = width * 4
    if offset < 54 or offset + stride * height > len(data):
        raise ValueError("Truncated upstream bitmap")
    pixels = bytearray(width * height)
    for row in range(height):
        stored_row = height - row - 1 if signed_height > 0 else row
        source = data[offset + stored_row * stride:offset + (stored_row + 1) * stride]
        pixels[row * width:(row + 1) * width] = source[3::4]
    if not any(pixels) or all(value == 255 for value in pixels):
        raise ValueError("The original bitmap alpha channel is missing")
    return width, height, bytes(pixels)


def brand_alpha(text: str) -> tuple[int, int, bytes]:
    # Read literal rectangles from the original C function, without compiling
    # firmware code or approximating its silhouette with another vector mark.
    begin = text.index("void render_static_bootlogo(void)")
    end = text.index("bool render_ticker_logo", begin)
    function = text[begin:end]
    loop = re.search(r"for\s*\(u32 row = 0; row < (\d+); row\+\+\)", function)
    offset = re.search(r"u32 offset = row < (\d+) \? row : (\d+) - row;", function)
    stripes = [(int(x), int(y), int(width)) for x, y, width in re.findall(
        r"_exo_logo_rect\((\d+) \+ offset, (\d+) \+ row, (\d+), 1, EXO_LOGO_ACCENT\)", function)]
    if not loop or not offset or len(stripes) != 2:
        raise ValueError("The original double-chevron construction was not recognized")
    height, split, last = int(loop.group(1)), int(offset.group(1)), int(offset.group(2))
    if not 0 < height <= 1024 or split * 2 != height or last != height - 1:
        raise ValueError("Unexpected upstream chevron geometry")
    if len({y for _, y, _ in stripes}) != 1 or any(not 0 < width <= 256 for _, _, width in stripes):
        raise ValueError("Unexpected upstream stripe geometry")
    row_offsets = [row if row < split else last - row for row in range(height)]
    left = min(x for x, _, _ in stripes)
    width = max(x + max(row_offsets) + length for x, _, length in stripes) - left
    if width <= 0 or width > 2048:
        raise ValueError("Invalid brand width")
    pixels = bytearray(width * height)
    for row, shift in enumerate(row_offsets):
        for x, _, length in stripes:
            start = row * width + x - left + shift
            pixels[start:start + length] = b"\xff" * length
    return width, height, bytes(pixels)


def scale_icon_alpha(width: int, height: int, alpha: bytes, size: int) -> bytes:
    """Area-average the original mask, with exact rational geometry.

    Preserve aspect ratio in a centered seven-eighths-size box, matching the
    native 64-pixel HICON's 56-pixel fit. Integer overlap areas make results
    independent of floating-point rounding or third-party image libraries.
    """
    if len(alpha) != width * height or not width or not height or size not in ICON_SIZES:
        raise ValueError("Invalid application-icon mask geometry")
    maximum = max(width, height)
    denominator = 16 * maximum
    step = 14 * size
    left = size * (8 * maximum - 7 * width)
    top = size * (8 * maximum - 7 * height)
    area = denominator * denominator
    output = bytearray(size * size)
    for y in range(size):
        y0, y1 = y * denominator, (y + 1) * denominator
        first_y = max(0, (y0 - top) // step)
        last_y = min(height - 1, (y1 - top - 1) // step)
        for x in range(size):
            x0, x1 = x * denominator, (x + 1) * denominator
            first_x = max(0, (x0 - left) // step)
            last_x = min(width - 1, (x1 - left - 1) // step)
            total = 0
            for sy in range(first_y, last_y + 1):
                overlap_y = min(y1, top + (sy + 1) * step) - max(y0, top + sy * step)
                for sx in range(first_x, last_x + 1):
                    overlap_x = min(x1, left + (sx + 1) * step) - max(x0, left + sx * step)
                    total += alpha[sy * width + sx] * overlap_x * overlap_y
            output[y * size + x] = (total + area // 2) // area
    return bytes(output)


def rgba_png(size: int, alpha: bytes, rgb: int) -> bytes:
    if len(alpha) != size * size or not 0 <= rgb <= 0xFFFFFF:
        raise ValueError("Invalid application-icon color or coverage")
    foreground = bytes(((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255))
    rows = bytearray()
    for y in range(size):
        rows.append(0)  # PNG filter None; alpha is straight/unassociated.
        for value in alpha[y * size:(y + 1) * size]:
            rows.extend(foreground if value else b"\0\0\0")
            rows.append(value)

    def chunk(kind: bytes, data: bytes) -> bytes:
        return (struct.pack(">I", len(data)) + kind + data +
                struct.pack(">I", zlib.crc32(kind + data)))

    return (b"\x89PNG\r\n\x1a\n" +
            chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b""))


def application_icon(width: int, height: int, alpha: bytes, rgb: int) -> tuple[bytes, list[dict]]:
    """Standard multi-size ICO containing lossless 32-bit RGBA PNG images."""
    payloads, frames = [], []
    for size in ICON_SIZES:
        scaled = scale_icon_alpha(width, height, alpha, size)
        image = rgba_png(size, scaled, rgb)
        payloads.append(image)
        frames.append({"width": size, "height": size,
                       "alpha_sha256": sha256(scaled), "png_sha256": sha256(image),
                       "png_bytes": len(image)})
    offset = 6 + 16 * len(payloads)
    directory = bytearray(struct.pack("<HHH", 0, 1, len(payloads)))
    for size, image in zip(ICON_SIZES, payloads):
        encoded_size = 0 if size == 256 else size
        directory.extend(struct.pack("<BBBBHHII", encoded_size, encoded_size, 0, 0,
                                     1, 32, len(image), offset))
        offset += len(image)
    return bytes(directory) + b"".join(payloads), frames


def atomic_write(path: Path, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, temporary = tempfile.mkstemp(prefix=path.name + ".tmp-", dir=path.parent)
    try:
        with os.fdopen(fd, "wb") as stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--res-pak", type=Path, required=True, help="Matching official Nyx resource pack")
    parser.add_argument("--res-pak-sha256", required=True, help="Previously verified complete resource-pack SHA-256")
    parser.add_argument("--res-pak-origin", default="Provided matching resource pack; SHA-256 pinned by invocation")
    parser.add_argument("--output", type=Path, default=ROOT / "include/companion/generated/upstream_icon_data.hpp")
    parser.add_argument("--ico-output", type=Path, default=ROOT / "resources/exoboot.ico")
    parser.add_argument("--provenance", type=Path, default=UPSTREAM / "ICON_ATLAS_MANIFEST.json")
    parser.add_argument("--check", action="store_true", help="Verify existing generated files without writing")
    args = parser.parse_args()
    expected = args.res_pak_sha256.lower()
    if not re.fullmatch(r"[0-9a-f]{64}", expected):
        raise ValueError("A full pinned resource-pack SHA-256 is required")
    manifest = json.loads(SOURCE_MANIFEST.read_text(encoding="utf-8"))
    if manifest.get("commit") != FIRMWARE_COMMIT:
        raise ValueError("Firmware source manifest changed; review the mapping before regenerating")
    pack_record = manifest.get("external_files", {}).get("external/res.pak")
    if not pack_record or pack_record.get("sha256") != expected:
        raise ValueError("Resource-pack SHA-256 is not the independently verified manifest input")
    if args.res_pak.stat().st_size != pack_record.get("bytes") or not 0 < args.res_pak.stat().st_size <= 16 * 1024 * 1024:
        raise ValueError("Unexpected resource-pack size")
    pack = args.res_pak.read_bytes()
    if sha256(pack) != expected:
        raise ValueError("Resource-pack digest mismatch; no icon output was generated")
    height, base, entries, symbols = read_font(manifest)
    if base + entries[-1][1] + entries[-1][0] * height > len(pack):
        raise ValueError("Resource pack is too small for the original symbol font")
    atlas = bytearray()
    records, icons = [], []
    brand = None
    for name, kind, source in MAPPING:
        proof = {"icon": name, "kind": kind, "source": source}
        if kind == "symbol":
            index = symbols.get(source, -1)
            if not 0 <= index < len(entries):
                raise ValueError(f"Missing real source glyph: SYMBOL_{source}")
            width, relative = entries[index]
            glyph_height = height
            start = base + relative
            alpha = pack[start:start + width * height]
            if not any(alpha) or all(value == 255 for value in alpha):
                raise ValueError(f"Resource glyph SYMBOL_{source} has no usable alpha mask")
            proof.update(symbol="SYMBOL_" + source, index=index, pack_offset=start,
                         font_source=FONT_SOURCE, mapping_source=SYMBOL_SOURCE)
        elif kind == "bitmap":
            width, glyph_height, alpha = bitmap_alpha(verified_source(source, manifest))
        else:
            width, glyph_height, alpha = brand_alpha(verified_source(source, manifest).decode("utf-8"))
        records.append((name, width, glyph_height, len(atlas), len(alpha)))
        if name == "Brand":
            brand = (width, glyph_height, alpha)
        proof.update(width=width, height=glyph_height, alpha_sha256=sha256(alpha))
        icons.append(proof)
        atlas.extend(alpha)
    for route_index, (name, route, key, alpha) in enumerate(read_menu_icons()):
        records.append((name, 24, 24, len(atlas), len(alpha)))
        icons.append({"icon": name, "kind": "menu-alpha4", "source": "latest_ui/" + MENU_SOURCE,
                      "commit": LATEST_UI_COMMIT, "route": route, "route_index": route_index, "key": key,
                      "width": 24, "height": 24, "alpha_sha256": sha256(alpha), "license": "ISC/Lucide"})
        atlas.extend(alpha)
    theme = verified_source(THEME_SOURCE, manifest).decode("utf-8")
    accent_match = re.search(r"^#define\s+EXO_ACCENT\s+0x([0-9A-Fa-f]+)u\s*$", theme, re.M)
    if brand is None or not accent_match:
        raise ValueError("Original brand mask or source accent is unavailable")
    accent = int(accent_match.group(1), 16)
    ico, ico_frames = application_icon(*brand, accent)
    lines = [
        "// Generated by scripts/generate_upstream_icons.py; do not edit.",
        "// Original Exoboot/Nyx assets: GPL-2.0; latest menu icons: ISC/Lucide.",
        "// Retain resources/upstream/LICENSE and original latest_ui menu icon notices.",
        "// Firmware commit: " + FIRMWARE_COMMIT,
        "// Resource-pack SHA-256: " + expected,
        "#pragma once", "#include <array>", "#include <cstdint>", "",
        "namespace companion::assets::detail {",
        "struct IconRecord { unsigned width, height, offset, size; };",
        f"inline constexpr std::array<IconRecord, {len(records)}> kIcons{{{{"
    ]
    for name, width, glyph_height, offset, size in records:
        lines.append(f"    {{{width}, {glyph_height}, {offset}, {size}}}, // {name}")
    lines += ["}};", f"inline constexpr std::array<std::uint8_t, {len(atlas)}> kAlpha{{{{"]
    for offset in range(0, len(atlas), 24):
        lines.append("    " + ",".join(str(value) for value in atlas[offset:offset + 24]) + ",")
    lines += ["}};", "} // namespace companion::assets::detail", ""]
    output = "\n".join(lines).encode("utf-8")
    proof = {"schema": 1, "generator": "scripts/generate_upstream_icons.py",
             "firmware_commit": FIRMWARE_COMMIT, "source_manifest_sha256": sha256(SOURCE_MANIFEST.read_bytes()),
             "resource_pack_sha256": expected, "resource_pack_origin": args.res_pak_origin,
             "format": "top-down tightly packed 8-bit alpha coverage; color supplied by renderer",
             "icon_mapping": "First 20: original baseline asset selection; appended 17: exact latest UI route indices 0..16",
             "latest_ui_commit": LATEST_UI_COMMIT, "latest_ui_manifest_sha256": sha256(LATEST_UI_MANIFEST.read_bytes()),
             "generated_header_sha256": sha256(output), "atlas_bytes": len(atlas), "icons": icons,
             "application_icon": {"source": LOGO_SOURCE, "palette_source": THEME_SOURCE,
                 "foreground_rgb": f"{accent:06X}", "sha256": sha256(ico), "bytes": len(ico),
                 "format": "ICO with RGBA PNG frames; centered exact-area-scaled original brand",
                 "frames": ico_frames}}
    proof_bytes = (json.dumps(proof, indent=2, ensure_ascii=False) + "\n").encode("utf-8")
    if args.check:
        if args.output.read_bytes() != output or args.ico_output.read_bytes() != ico or args.provenance.read_bytes() != proof_bytes:
            raise ValueError("Generated icons/provenance differ from the verified source inputs")
        print(f"Verified {len(icons)} genuine upstream masks, {len(atlas)} alpha bytes, {len(ico_frames)} ICO sizes")
    else:
        atomic_write(args.output, output)
        atomic_write(args.ico_output, ico)
        atomic_write(args.provenance, proof_bytes)
        print(f"Generated {len(icons)} genuine upstream masks, {len(atlas)} alpha bytes, {len(ico_frames)} ICO sizes")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, KeyError, struct.error) as error:
        raise SystemExit(f"Icon extraction failed: {error}") from error
