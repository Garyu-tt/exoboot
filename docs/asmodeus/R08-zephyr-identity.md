# ZEPHYR R08 — native icon and expanded control center

Tracks #265 and draft #266; starting HEAD 4d93710548ed4948f18cf09501c9b8f007bc03bf.

## Approved identity

The original Lucide 0.456.0 wind.svg is unchanged (blob
a6498753d927337d68a41cdaf7b35f54bb7690e8) and its license remains alongside.
tools/zephyr/generate_wind.py rasterizes the original paths at 32x32,
quantizes alpha to 16 levels and packs high nibble first. Nyx uses the
existing LV_IMG_CF_ALPHA_4BIT decoder and image.color #8DE1D3. The mask
is 512 bytes, compiled into the firmware; no SVG engine or external asset
load is needed. The surrounding UI retains the existing Nyx theme.

Reviewed LVGL sources at the R07 base: lv_draw_img.c provides alpha4
decoding and obtains its color from decoder_style->image.color.
The descriptor follows the existing image descriptor conventions.
No target rendering or framebuffer capture was performed.

## Native navigation

Eight explicit rows reuse existing Nyx screens:
memory/ASMODEUS startup observation, cached Wi-Fi, saved public Wi-Fi
profiles, virtual disk inspection, optical image inspection, USB device
services, MEAPI/IPMI public draft, and system overview. Scroll controls
are provided for the expanded menu. Opening ZEPHYR does not activate
a network, USB session or storage export. USB Device Services retains
its native explicit access-mode controls. The IPMI view is a local draft,
not a live endpoint. No new privileges, credentials or tuning actions.

## Reproduce host asset check

    python tools/zephyr/generate_wind.py exoboot/zephyr/assets/wind.svg exoboot/zephyr/assets/wind_alpha4.h --check

Actual local run: CairoSVG 2.8.2 / Pillow 12.3.0, reproducibility PASS.
A strict C11 host check of the generated array also passed: 512 bytes,
328 nontransparent pixels, 166 opaque pixels, transparent outer rows.
Generated asset blob 253ace1a7700e720e86e996c6c532d8b387fab1b and
generator blob 98551c60b25abc9f029c0c8690c6dc46134cd168 match local inputs
and GitHub readback. Nyx gui.c readback matched submitted source
(blob 6cf2c65993ed756962b2253fd65111e8e98a450e).
The host asset test does not prove target GUI rendering.

## Remaining gates

No ARM target toolchain was available in this environment; no Nyx compile,
CI, emulator or physical-device test is claimed. Validate icon appearance,
row scroll and nested navigation on the exact HEAD. R07 hotkey target
acceptance is still pending. No active WLAN or runtime overlay yet.
Next: establish a shared read-only provider contract for MEAPI/ZEPHYR,
Mariko discovery and live telemetry with explicit ownership/lifetime.
No Horizon removal or hardware setting changes.
