# Obsidian R11 - shared operation and review screen

Baseline R10 96f6b243. Backup, restore, file-based emuMMC and
partition-based emuMMC now share widgets/exo_operation.c.
The component provides the native backend's info, log, progress,
percentage and finish labels; phase-specific backup/restore bar
colors remain assigned by the caller. Contexts are zero-initialized.
The synchronous operation stays in the original full-screen geometry
with disabled header controls, and the existing backend owns all
storage actions, cancellation, confirmation and result messages.
Manual maintenance refreshes the display without running normal UI
input tasks. After the backend returns, the same tracked window
returns to the right viewport, retains native results, and enables
scroll controls. Untracked overflow windows remain full screen.
Result height is measured after return; no success is inferred from
a void return or from a 100 percent progress bar.

Validation: 33 route checks, 14 visual/geometry/lifecycle checks
(including 24 cleanup permutations and tracked/overflow viewport
restoration), 6 MEAPI Python checks. ARM Nyx 537213 bytes
(-600 vs R10), SHA256
7056240980538b9376c8b4f7c8338acbf49ab0d6ccb847401b055ecce44b8f52.
Existing unused-function and RWX warnings remain.
These tests are source-level and mocked lifecycle checks, not real
storage execution or device rendering. Long live logs may exceed
the active viewport; completed results can be scrolled. Archive-bit
repair, firmware export and partition/flashing progress remain
separate native workflows. No device update or storage writes.
