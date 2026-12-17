# Companion R02 vector UI — source review

Scope: isolated `companion/unified-visual-r02-20261217` worktree, based on
`5e69f44d02e742575fa38de7d4878378ffc06959`. The original Companion worktree
was not changed. This record establishes source readiness, not runtime acceptance.

## Frozen executable inputs

| Input | SHA-256 |
| --- | --- |
| `src/ui.cpp` | `db40e8a8ecb2d69e749383a7d88010baf9336b4118b4dc1e24b5cbfe0f397528` |
| Canonical SVG compiler | `780d5aed9e7cf31598330cc1b7764539bcdb6c32fe05abf5b99ae238635e4acf` |
| Canonical and mirrored `generated/vectors.h` | `afc44f6e335f329d845eb01dbda647ef4b79c54aac4d084642c0d20fd225cfdc` |
| Canonical and mirrored `windows/vector_d2d.hpp` | `7404f46d8418ea329212b7ff99e0b678e35ec8df7dac24d9c065ee014367bcf9` |
| Mirrored `SOURCE_MANIFEST.json` | `57b576d7f92f1ceb1cff731026b04d780c46d1682512c328f17e22944d5320de` |
| Transparent Companion ICO | `877f1e9ec787ebc2b2ae14bf9e07b52e8d4924d0f3d1f577ad5769ac1349d5ba` |

## Shared geometry and lifetime

The canonical compiler emits 118 assets, 293 shapes and 2,658 commands.
R01 provenance and source hashes remain in the generated manifest. Arcs are
converted to cubics without an intermediate raster; no SVG parser ships in
Companion. Native icons use Direct2D path geometry at the requested size.
The shared painter is also consumed by Connect. Factory geometry survives
target loss. Per-control DC target and brush are released together, including
failed `BindDC` and device-loss paths. The painter restores the caller's
transform and brush color. Large/small HICON handles are replaced on DPI
change and released after replacement; resource version is read from the EXE.

The first authorized Nyx compile exposed an enum collision between the path
close opcode and the Close icon. The central generator and painters now use
`EXV_OP_MOVE`, `EXV_OP_LINE`, `EXV_OP_CUBIC`, `EXV_OP_CLOSE`. The icon remains
`EXV_CLOSE`. A full-header comparison against the previous generated text,
normalizing only those opcode identifiers, passed: asset order, IDs and
geometry are unchanged. This supersedes previous generated-header digests.

## Interaction and preserved contracts

Five permanent Exoboot roots and the shared router remain authoritative.
Root focus/hover changes presentation; middle focus/hover opens a read-only
inspector with shared short/expanded copy. No focus/hover handler dispatches
a device write. Explicit activation enters the existing functional panel.
Brand, title and actual application version appear on Home, not in persistent
chrome. The top strip uses cached observations and a clearly named PC clock;
unavailable voltage and radio state are not inferred from icons.

Zephyr is a UI-only shade with four presentation sections. It uses cached
state, hides the underlying WebView, blocks underlying controls and restores
live prior focus when dismissed. It creates no owner, shared context or
provider instance. Explicit Open enters an existing canonical function.

Native BUTTON/COMBOBOX/TRACKBAR/EDIT/LISTVIEW classes are retained. Styling
uses custom drawing rather than replacing controls with nonsemantic hit
regions. High-contrast fallbacks, accessible names, visible focus and the
three-column keyboard paths remain. Native dropdown/provider behavior still
requires Windows acceptance. The existing themed right-viewport scrollbar
and wheel/page-key paths are retained.

Gamepad selector/slider adjustment is a temporary edit: A/Enter confirms,
B/Esc cancels. A slider confirmation changes only the draft; the existing
Apply action remains separate. Owner CAS versions, verified write receipts,
Guest/offline boundaries, one-shot archive/session update acknowledgement
and explicit Install remain unchanged. Backend sources were not edited.

## Independent findings and closure

The desktop-services reviewer identified four concrete issues; all are fixed
in the frozen UI hash and were independently reread:

1. Combo/Slider were missing from subclass admission. Their paint and
   focus-loss cancellation handlers are now connected.
2. Snapshot refresh could overwrite an unconfirmed selection. Unrelated
   snapshots now preserve it. Actual session, locale, list, availability or
   owner-value changes cancel against the old input before replacement.
   Route/inspector/explicit Read also cancel before hiding or reloading a
   control. A previously confirmed dirty draft survives cancellation.
3. Five new header controls were absent from the custom Tab ring. All visible,
   enabled header controls now participate.
4. Failed `BindDC` retained a failed target. Target and brush are now discarded
   so the next draw can recreate them.

## Verification boundary

Completed: source review, `git diff --check`, deterministic SVG generator
`--check`, opcode-only normalized-header equality, and read-only comparison
of all seven explicit shared mirror files. The mirror writer changes only
its allowlisted paths and records exact source hashes.

No C/C++ compiler, EXE or physical-console action was run by this agent for
this UI revision. Parent-controlled R20/build and Windows checks remain
necessary: actual dropdown painting, Toggle/Invoke providers, focus/hover
selection, controller edit cancellation, shade capture/focus, small-work-area
layout and DPI transitions. No hardware, firmware feature or final release
qualification is claimed by this document.
