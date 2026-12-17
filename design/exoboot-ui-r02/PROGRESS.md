# Progress — 2026-12-17

## Saved source

Canonical semantic tokens, deterministic SVG-to-command and route/presentation
generation, native and Direct2D adapters, actual Nyx/Web/Companion changes and a
new native Connect observer are saved in isolated worktrees. The latest owner
direction is the four-section Zephyr drawer; the older recursive UI proposal is
not the implementation target. See GUIDE.md and PARITY.md for actual ownership.

The editable catalog contains 73 design references covering routes, components,
connection/authorization states, guest/offline modes, theme draft/conflict,
updates/consent/progress, telemetry/empty, IPMI, overlays, notifications and
module availability. References are marked synthetic. The SVG viewport export
defect observed in the first image render was corrected with explicit transforms.
Home and theme images were visually inspected after correction. Further product
runtime screenshots and exact validation results are recorded separately.

## Executed checks

- Final Web JavaScript syntax and all canonical generator consistency checks passed.
- Existing console protocol test: 3 passed (automatic connection/pause/revoke,
  cross-epoch rejection, 401/in-flight cancellation). These are Node fixtures.
- Existing HTTP tests: 11 passed. No physical device was used.
- Chromium 156: 23 real-renderer checks passed, zero runtime JS errors. The gateway
  was synthetic; captures include desktop/daylight/drawer/modal/390px/telemetry.
- Connect SVG-to-ICO deterministic check passed. Native controls retain semantics
  while their shared painting receives separate exact-source review/build evidence.
- Independent Nyx, Companion, Web, Connect and Exodus source reviews are saved.
  The portable native C vector/cache/Zephyr fixture passed with GCC 14 and `-Werror`.
- Nyx ARM build passed: 745,261 bytes, SHA-256 `a5b71604a7dcaa3f32c5f2e4105be5e41d172388a1e612fbbc5ec9c107b97cc8`.
- Existing route and Obsidian regression suites passed: 35 + 46. Three obsolete
  visual expectations were corrected after independent review; no assertions
  were skipped, no golden boot frames changed, no production source changed.
- The final Connect shared-control-paint revision built successfully:
  1,469,440 bytes, SHA-256 `c5d54ac09ee233f2939b84fa859e0ec314d1fa88ff1898aee70f553086e783c4`.
- Companion compiled twice in separate clean directories. All eight outputs were
  byte-identical. The new 1,814,528-byte EXE has SHA-256
  `cf8d7fa114d6ba2a963bef6f247bc4a3f771d37c3cf924c535576335a8e7cedf`.
- Companion launched on Windows with `--offline --offline-profile VisualR02`;
  real screenshots and native control checks are saved separately. The owner's
  ordinary profile is unchanged. Final desktop qualification has its own receipt.
- Exodus host fixtures/smoke and two-directory NRO/ELF reproduction passed.
  Its source is published as [EXODUSx1 PR428](https://github.com/Garyu-tt/EXODUSx1/pull/428),
  without a merge or physical launch.

## Environment and evidence

The writable private server project is available; the root filesystem was not
remounted. Chromium and dependencies for Web QA are extracted into that private
project, without package installation or changes on the owner's laptop. Local
browser launch attempts failed due missing executable/runtime and are not tests.

The prior Companion checkpoint was frozen separately before visual R02. Its
old EXE/build evidence does not validate these new visual sources. The current
R02 receipts explicitly identify the new inputs and outputs. No Switch
flash, device command, new console authentication or hardware acceptance has
occurred in this visual lane.
