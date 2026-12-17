# Exoboot UI Backlog

Ordered work queue for the UI/UX surface. Each entry states the defect, the
evidence, and what "done" means. Blocked items say why.

## P1 — in progress

### 1. First column does not match the approved architecture

**Evidence.** `nyx/nyx_gui/frontend/gui.c` (`_exo_create_sidebar`) builds a
flat vertical list: 12 `EXO_ROUTE` entries as 218x38 buttons at a 42px pitch,
grouped by three text headings (`SYSTEM`, `PLATFORM`, `ADMINISTRATION`).
The mission requires five primary sections, evenly distributed over the
available height, icon above label. `registry/README.md` states the same
gap in its own words.

**Done when.** Five sections exist with icon+label; all 12 existing page IDs
remain reachable; `_exo_sidebar_route` keeps its current unwinding semantics;
the route registry is the only place the mapping is described; a host test
asserts the five-section layout and the ID set.

**Blocker.** Needs an owner decision, because it changes the approved
architecture and the visual identity of the primary navigation. Prepared as
a separate branch, not a direct edit to `master`.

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

### 4. Host visual gate cannot build its C harnesses here

**Evidence.** `cc`/`gcc` from devkitPro MSYS2 abort at startup with
`couldn't create signal pipe, Win32 error 5`. Four tests are skipped with that
reason. They cover the boot-logo framebuffer golden hashes, the theme
migration predicate, the detail-navigation lifecycle and the native release
context.

**Done when.** A working toolchain exists in the verification environment and
the suite reports 27 passed, 0 skipped. Until then the skip is the honest
state and must not be described as a pass.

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
