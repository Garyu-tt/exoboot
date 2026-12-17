# Native R02 source handoff

Status: **implementation written; self-review complete; independent review and
compilation pending**. No fixture executable or hardware operation was run.

The change belongs to the isolated `exoboot-visual-r02` tree, based on public
`46b741f4f51efd6525c22e1aa53caa2538a34815`. Exact source and dependency SHA-256 values
are recorded in `evidence/native-r02-source-freeze.json`. The implementation does
not depend on the older unpublished `88caf8a` firmware interface integration.

## Implemented scope

- Five native roots keep IDs 12–16 and cover the full rail height. Root icons use
  the shared final-size 52px token, centered above the label; the twelve legacy
  routes retain IDs 0–11 and their original callbacks.
- The middle list keeps press/focus preview separate from activation. Summaries
  are single-line native descriptions; the existing Inspector keeps full native
  text. No unrelated rewrite of the root router or focus algorithm was made.
- Home uses the original Exoboot brand vector and real firmware version. Header
  icons use the shared vectors and existing telemetry/status labels. Missing
  network capabilities remain unknown/unavailable.
- A top Zephyr drawer presents System, Modules, Connections and Settings. Its
  borrowed view model preserves the original five-folder module descriptors.
  Existing route and capability checks guard leaf dispatch; ISO/disk callbacks
  additionally require the resulting route to be live and unobstructed.
- Ordinary closing deletes only the drawer, restores a still-live close/focus
  identity, and never activates a row. The existing screen, drafts and scroll
  objects remain alive. Existing modal hit ownership guards opening. Drawer
  cleanup uses LVGL's existing animation cancellation, with no deferred action.
- The portable runtime view observes an existing OS-only `exo_zr`, including its
  right-third rectangle. The Capture+HOME lifecycle and the prohibition on a
  Preboot runtime context are unchanged. An installed OS adapter is not claimed.
- Final-size AA cache: bounded dimensions/commands/edges/subdivision, nonzero
  fill, round strokes, 4×4 sample coverage, original brand RGB, cache tint/size
  identity, synchronous borrowed pixel use, and bounded LRU accounting.

## Self-review checks

Read the changed frontend against the original native root/row callbacks,
`_exo_live_hit`, the detail close guard, LVGL object/animation cleanup and the
synchronous image decoder. Read the pure view-model mapping against the actual
`zephyr_builtins.h`, `zephyr_native_caps.h`, `zephyr_shell.h` and
`zephyr_runtime.h`. Read raster allocation, dimensions, scanline crossing bounds,
stroke union coverage, alpha blending and LRU eviction paths. No hardware owner,
USB/MEAPI implementation, boot path, translation source or provider descriptor
was edited.

`git diff --check` on the owned tracked files returned exit 0 with no output.
This is a whitespace/source check, not a compiler result. The new synthetic test
source covers shipped-vector geometry, output bounds, coverage and cache reuse,
as well as native group mapping, capability gating, borrowed-descriptor
immutability and OS/Preboot surface separation. Its execution remains pending.

## Remaining validation

Root review identified one admission/presentation gap: Modules initially listed
only two named built-ins. That allowlist is now replaced by all registered
non-core modules, excluding `system`, `connectivity`, `meapi` and the recursive
`exoboot` alias. A targeted source fixture registers a third-party descriptor,
verifies its five folders and opaque leaf ID remain available in the model, and
verifies the Exoboot alias is omitted. Native capability admission still denies
an unknown action. This fix does not change registry ownership or registration.

Root's presentation review also removed developer-facing READ/MENU prefixes
from the second row line and unified the quick entry as Remote control (IPMI).
The original 32px header remains a documented legacy geometry constraint; its
30px button does not meet the shared 44px general touch-target recommendation.
Expanding that viewport and the native legacy dialogs is outside this scoped
change. No hardware/touch/latency acceptance is inferred from the source.

The parent owns the source-review/build gate. Required subsequent evidence is
the synthetic C fixture, Nyx link/build, and an authorized native visual/input
check. No claim is made here about physical frame time, power/recovery behavior,
installed OS rendering, native Cyrillic glyph coverage or visual acceptance on
the actual display. Existing ASCII bitmap-font limitations remain unchanged.

The separate Exodus frontend discovered at `Garyu-tt/EXODUSx1` is a later isolated
presentation task. Its absence from the Exoboot native provider registry does
not mean that Exodus has no UI.
