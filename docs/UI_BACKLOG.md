# Exoboot UI Backlog

Ordered work queue for the UI/UX surface. Each entry states the defect, the
evidence, and what "done" means. Blocked items say why.

## P1 — in progress

### 1. First column does not match the approved architecture

**Was.** `_exo_create_sidebar` built a flat vertical list: 12 `EXO_ROUTE`
entries as 218x38 buttons at a 42px pitch, grouped by three text headings
(`SYSTEM`, `PLATFORM`, `ADMINISTRATION`).

**Now.** Column 1 is exactly five sections, evenly stacked over the 592px
content band, each an icon above its own label and with no background plate.
Column 2 is a separate container (`exo_nav_column`) rebuilt from the registry
on every section change and holding only that section's routes. The section
mapping lives in `registry/sidebar_routes.inc` and nowhere else; the page ID
set is unchanged (12) and `_exo_sidebar_route` keeps its exact unwinding
semantics, because the section handler re-enters it through the real button.
`_exo_sync_section` keeps both columns correct when the tabview changes page
from anywhere else (boot, save reload).

**Verified.** `test_sidebar` and `test_r13_visual_hierarchy` assert the
five-section geometry, the second container, the stripe and the sync call.
Full Nyx ARM build: 153/153 objects, `output/nyx.bin` 606309 bytes.
Device acceptance still pending.

## P2

### 2. No vector icon sources

**Evidence.** No `.svg` file exists anywhere in the checkout. The only UI
imagery is four legacy BMP buttons under `nyx/resources/`. The mission makes
SVG the primary source format with build-time conversion for platforms
without native SVG.

**Done when.** An editable SVG set lives in the repository with a documented
conversion step, icons are transparent and on a common grid, and the
bootloader uses them without adding a runtime SVG parser.

### 3. Light theme is absent

**Evidence.** `bdk/exo_ui_theme.h` defines only the Obsidian dark palette. A
device configured with a light background falls back to whatever the legacy
LVGL theme provides, which is not a designed light theme.

**Done when.** A light palette exists as tokens, every component resolves
through tokens rather than dark-only literals, and contrast is verified for
both palettes.

### 4. Host visual gate still skips its four C harnesses

**Evidence.** `cc`/`gcc`/`make` from devkitPro MSYS2 abort at startup with
`couldn't create signal pipe, Win32 error 5`. Only the MSYS2 runtime is
affected: `arm-none-eabi-gcc` (devkitARM 16.1.0) and `aarch64-none-elf-gcc`
(devkitA64 16.1.0) both run and produce objects.

**Remaining gap.** The four skipped tests are host C harnesses, so they need a
*host* compiler, not an ARM one. The Nyx build itself is no longer blocked: it
is driven by devkitARM and completes. Closing this item needs a working host
`cc` (a different machine, a non-MSYS2 toolchain, or `CC=` pointing at one).

**Not a pass.** The suite reports `OK (skipped=4)`; that is the honest state
and must not be described as full coverage.

## P3

### 5. No automated screenshot or visual-regression capture

**Evidence.** All current checks are source-level string/geometry assertions
plus arithmetic contrast. Nothing renders a frame and compares it to a
baseline, except the boot-logo PPM hash when the compiler is available.

**Done when.** A headless LVGL render produces reference frames for the core
screens and a diff gate fails on unintended change.

### 6. Status band shows values it may not own

**Evidence.** `_create_status_bar` in `gui.c` builds time, temperature,
battery, current and voltage labels at fixed positions. This must be
re-verified against what the backend actually reports before any claim about
accuracy is made.

**Done when.** Each indicator is proven to be driven by a real reading, and
anything unavailable is shown as unavailable rather than as a zero.

### 7. Companion window chrome and fullscreen transition

**Evidence.** Not present in this checkout. The desktop Companion sources
live in a separate tree, so this item cannot be worked here.

**Done when.** Worked in the Companion repository; tracked there, not here.
