# Exoboot Design System (Obsidian)

Single visual standard for every Exoboot component: bootloader/Nyx UI,
Zephyr, Companion, Connect, KVM/IPMI surfaces and installers.

This document describes what the code in this checkout actually does. It is
not a wish list. Every value here is traceable to a definition in
`bdk/exo_ui_theme.h` or to a named file below.

## 1. Source of truth

| Concern | File | Notes |
|---|---|---|
| Colour + geometry tokens | `bdk/exo_ui_theme.h` | No LVGL or hardware dependency |
| Shared row/chrome styles | `nyx/nyx_gui/frontend/theme/flat_rows.h` | Row surfaces, focused state |
| Modal / scrim / buttons | `nyx/nyx_gui/frontend/overlays/exo_modal.c` | All dialogs go through this |
| Route table | `nyx/nyx_gui/frontend/registry/sidebar_routes.inc` | Stable page IDs |
| Settings table | `nyx/nyx_gui/frontend/registry/setup_settings.inc` | Stable setting IDs |
| Widgets | `nyx/nyx_gui/frontend/widgets/*.h` | Presentation-only helpers |

Anything that hardcodes a colour, corner radius or border width outside these
files is a defect. The token set below is the complete allowed vocabulary.

## 2. Colour tokens (Obsidian, dark)

| Token | RGB | Role |
|---|---|---|
| `EXO_BASE` | `0x0A0E15` | Deepest background |
| `EXO_DEEP` | `0x090C12` | Recessed wells |
| `EXO_CHROME` | `0x131A24` | Sidebar rail, window chrome |
| `EXO_SURFACE` | `0x141D29` | Resting row/card surface |
| `EXO_RAISED` | `0x182330` | Modal panel, dropdown body |
| `EXO_BORDER` | `0x293749` | Resting hairline |
| `EXO_ACTIVE` | `0x153D50` | Selected/pressed surface |
| `EXO_ACCENT` | `0x65CFFF` | Primary accent, focus ring |
| `EXO_ACCENT_MID` | `0x49A9D5` | Progress fill, toggle-on |
| `EXO_ACCENT_DARK` | `0x387A9E` | Accent shadow/depth |
| `EXO_TEXT` | `0xE4EAF2` | Primary text |
| `EXO_MUTED` | `0x9DAFC3` | Secondary text, hints |
| `EXO_DISABLED` | `0x30363D` | Disabled surface |
| `EXO_DISABLED_TEXT` | `0xA0A0A0` | Disabled text |

Status colours are reserved and are not part of the general palette:
`0x82D9B2` success/mint, `0xFFBF69` warning, `EXO_ACCENT` busy,
`EXO_MUTED` neutral, `EXO_DISABLED_TEXT` unavailable.

Contrast floor: every text/background pair used by the UI must reach 4.5:1.
This is enforced by `tools/check_obsidian_visual.py::test_palette_contrast`.

## 3. Geometry tokens

| Token | Value | Role |
|---|---|---|
| `EXO_UI_WIDTH` / `HEIGHT` | 1280 / 720 | Panel reference frame |
| `EXO_UI_CONTENT_HEIGHT` | 656 | Below the 64px status/header band |
| `EXO_UI_SIDEBAR_WIDTH` | 280 | First-column budget |
| `EXO_UI_MARGIN` | 32 | Content inset |
| `EXO_UI_ROW_WIDTH` / `HEIGHT` | 936 / 65 | Detail row box |
| `EXO_UI_ROW_STEP` | 74 | Row pitch |
| `EXO_UI_ROW_INSET` | 20 | Text inset inside a row |
| `EXO_UI_CORNER_ROW` | 3 | Row surface corner |
| `EXO_UI_CORNER_PANEL` | 0 | Modal, rail, progress, window chrome |
| `EXO_UI_BORDER_WIDTH` | 1 | Resting hairline |
| `EXO_UI_BORDER_FOCUS` | 2 | Focused/selected border |
| `EXO_UI_FOCUS_WIDTH` | 3 | Keyboard/controller focus ring |
| `EXO_UI_STRIPE_WIDTH` | 4 | Sidebar selection stripe |
| `EXO_UI_SECTION_COUNT` | 5 | Primary router sections (fixed) |
| `EXO_UI_SECTION_X` / `Y` / `W` | 12 / 8 / 216 | Section button box in column 1 |
| `EXO_UI_SECTION_ICON` / `GAP` | 26 / 6 | Section glyph box, gap between sections |
| `EXO_UI_NAVCOL_X` / `W` / `Y` | 240 / 200 / 8 | Column 2 origin and width |
| `EXO_UI_NAVCOL_ROW_H` / `ROW_STEP` | 44 / 46 | Column 2 route row box and pitch |
| `EXO_UI_METRIC_WIDTH` / `HEIGHT` / `STEP` | 304 / 100 / 316 | Metric tiles |

Corner and border widths are tokens, never literals. `EXO_UI_RADIUS` was
removed after it was found to be declared and unused while three components
each hardcoded their own value.

## 4. Typography

Two sizes are in use today, both from `interui`:

- `interui_30` — page headings, letter spacing 1, accent colour on the
  default theme.
- `interui_20` — body text, rows, modal copy, buttons.

Headings use `EXO_ACCENT` on a default theme; a custom palette substitutes
`COLOR_HOS_TURQUOISE_EX(n_cfg.theme_color)` so user themes are honoured.

## 5. Component rules

**Rows.** One surface per logical action. Resting: `EXO_SURFACE` fill,
`EXO_BORDER` hairline, `EXO_UI_CORNER_ROW`. Focused: `EXO_ACTIVE` fill with an
`EXO_ACCENT` border at `EXO_UI_BORDER_FOCUS`. Disabled: `EXO_DISABLED` fill
with `EXO_DISABLED_TEXT`.

**Modals.** A full-screen scrim at 60% black consumes outside clicks and
never executes an action. The panel is `EXO_RAISED`, square, bordered, and
centred. Buttons reuse the same resting/focused/disabled trio as rows.

**Focus ring.** Transparent fill, `EXO_ACCENT` border at
`EXO_UI_FOCUS_WIDTH`. The ring is decoration; the native LVGL object remains
the input owner.

**Progress.** Track `EXO_BORDER`, fill `EXO_ACCENT_MID`, square corners. Phase
colours for eMMC operations stay distinct because they carry meaning.

**Toggles, sliders, tabs.** The row (or native button) is the only input
owner; the indicator, track and underline are non-clickable decoration. This
keeps touch, Joy-Con, mouse and remote-pointer dispatch identical.

## 6. Theme compatibility

Obsidian applies only when the device runs the stock theme. The predicate is
`EXO_IS_DEFAULT_THEME(bg, hue)`, which matches the neutral backgrounds and
the legacy factory pair. Any genuinely custom background keeps the user's
palette; components take their colours from `lv_theme_get_current()` in that
case. Configuration files are never rewritten.

## 7. Navigation model

The primary router is two columns inside the 240px rail:

- **Column 1** вЂ” exactly five sections (`EXO_UI_SECTION_COUNT`), stacked evenly
  over the 592px content band. Each section is an icon above a label, with no
  background plate at rest; the selected one carries the left accent stripe.
  Section glyphs are drawn from LVGL primitives (three thin `lv_cont` bars in
  a 26x26 box), so no image asset and no SVG parser is required.
- **Column 2** вЂ” a transparent container at `EXO_UI_NAVCOL_X` holding only the
  routes of the active section. It is emptied and rebuilt on every section
  change, so the route set can never drift from the registry.
- **Column 3** вЂ” the existing tabview content, unchanged.

Switching happens on press only (`LV_BTN_ACTION_CLICK`); there is no hover
state. `registry/sidebar_routes.inc` is the single source of truth for the
page в†’ section mapping.

## 8. What this system does not yet cover

- Vector (SVG) icon sources. There are none in this checkout; the only
  bitmaps are four legacy `nyx/resources/icon_*.bmp` buttons, and the section
  glyphs are LVGL primitives rather than designed artwork.
- Light theme. Only Obsidian dark is implemented in the Nyx UI.
