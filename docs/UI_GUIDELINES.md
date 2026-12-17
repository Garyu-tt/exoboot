# Exoboot UI Guidelines

Working rules for anyone changing an Exoboot interface. These are constraints,
not suggestions: a change that breaks one of them is a defect even if the
screen looks good.

## 1. Architecture is fixed

The three-column model is approved and may not be altered without an explicit
owner decision:

1. **First column** — primary sections, distributed over the available
   height.
2. **Second column** — contextual navigation: subsections, folders, item
   lists. Nested levels open here and provide a way back.
3. **Third column** — content, settings, description and control of the
   selected element.

On the Home tab the second and third columns merge into a single information
space.

## 2. Interaction rules

- Content changes on **press only**. Hover must never switch a page; this is
  a console/mouse/touch hybrid and hover selection strands controller users.
- Do not duplicate a function in two places. If a second entry point is
  needed, it must call the same handler.
- Every persistent control has a stable ID in a registry file, not an
  anonymous index.
- A long-running operation never blocks the UI thread and always offers
  progress plus a way out where the backend permits cancellation.

## 3. Visual rules

- Use tokens from `bdk/exo_ui_theme.h`. Never write a raw colour, corner
  radius or border width in a component.
- Icons carry no background plate. App and component logos have transparent
  backgrounds.
- Line weight and visual geometry are consistent across one icon set.
- No element may be clipped, ellipsised where a wrap is possible, or scaled
  below legibility. Check long labels, not just the short ones.
- Decoration never costs performance. A static element must not be repainted
  on a timer.

## 4. Honesty rules

- No decorative buttons, fake gauges, or placeholders presented as working
  features.
- A control that cannot act must look and behave disabled, and say why on
  press (or on focus) rather than doing nothing silently.
- Never report a state you have not read from the hardware or backend. If a
  value is unknown, show unknown, not a plausible default.
- "Tested" means the test actually ran. A skipped test is reported as
  skipped, with the reason.

## 5. Platform rules

- Assume the Nintendo Switch frame: 1280x720, limited RAM and VRAM, no GPU
  compositing of arbitrary layers. Prefer LVGL primitives over images.
- Keep the boot path allocation-free where possible; a bootloader that
  fragments its heap fails on the third operation, not the first.
- Touch, Joy-Con, mouse and remote pointer all reach the same handlers. A
  feature that only works with one input is incomplete.

## 6. Verification rules

- Run `python tools/check_obsidian_visual.py` and
  `python tools/audit_ui_inventory.py` before claiming a UI change works.
- Add a source-level assertion for every visual invariant you introduce, so
  the next person cannot silently regress it.
- Hardware behaviour (real font metrics, panel rotation, controller focus)
  cannot be proven by a host test. Say so explicitly; do not imply coverage
  you do not have.
