# Exoboot UI Changelog

Newest first. Each entry names the commit, what changed, and how it was
verified. A skipped test is never listed as a pass.

## 2026-12-17 (this session)

### `ff2ebe4a` — refactor(ui): finish the corner-token migration in the remaining views

Six remaining literal corner values and one literal border width moved onto
the shared tokens: standard window header, window button and pressed state,
both on/off button helpers, the focus ring, `create_flat_button`, and the two
partition-manager separator backgrounds. `gui_options.c` and
`gui_tools_partition_manager.c` now include `exo_ui_theme.h` directly instead
of relying on a transitive include.

No value changed: every replaced literal was `0` or `1`, the same numbers the
tokens hold.

Verified: `check_obsidian_visual.py` 27 tests OK (4 skipped),
`audit_ui_inventory.py` exit 0.

### `fbe1d6ee` — refactor(ui): source corners and borders from one token set

`EXO_UI_RADIUS` was declared and used by nothing, while the real corner radius
had three sources of truth: `3` in `theme/flat_rows.h`, `0` in
`overlays/exo_modal.c`, `0` in the sidebar builder. Borders were literals too.

Replaced with `EXO_UI_CORNER_ROW`, `EXO_UI_CORNER_PANEL`,
`EXO_UI_BORDER_WIDTH`, `EXO_UI_BORDER_FOCUS`, `EXO_UI_STRIPE_WIDTH`, and
removed the dead token. `theme/flat_rows.h` includes the theme header itself.

Verified: 27 tests OK (4 skipped).

### `c321a4d8` — test(ui): make obsidian visual gate runnable under a confined sandbox

The gate was failing for tooling reasons, not UI defects:

- `tempfile.TemporaryDirectory()`/`mkdtemp()` create the directory with mode
  `0o700`, which drops the inherited sandbox-write entry a confined child
  needs, so the first write into a freshly created scratch directory raised
  `PermissionError`. Replaced with a plain `mkdir` under the checkout.
- `cc`/`gcc` from devkitPro MSYS2 abort at startup, so four harness tests
  failed with an opaque `CalledProcessError`. Added a single startup probe and
  `@require_cc`, which skips those tests with an explicit reason.

Result changed from "27 tests, 4 errors" to "27 tests, OK (skipped=4)" — an
honest result rather than a crash masking the other 23 passes.

No UI source, token or geometry changed.
