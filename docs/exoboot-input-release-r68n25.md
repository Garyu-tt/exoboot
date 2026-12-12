# R68n25 - native LVGL pointer release diagnostics

Baseline 1c22a28d. The existing LVGL pointer dispatch now exposes
a read-only diagnostic release context scoped to the exact object
receiving its native release signal. Reject direct action calls,
wrong target, wrong device type, non-release state, reset pending,
and active drag. Handled input resets advance a shared serial;
the Nyx provenance tracker invalidates old gestures when that
serial changes, including resets between sampling and callback.
Release attribution is one-shot. No action filtering or access
control changes; the public keyboard preview remains non-secret.

497 input-origin cases per x86-64, AArch64/QEMU and ASan/UBSan,
including 64 new reset/dispatch combinations. Native release
helper extracted from actual LVGL source and compiled with mock
types: 128 context combinations and scope cleanup. 25 visual/source
and 34 route tests pass; 239 MEAPI tests (233 pass, six skipped).
Nyx devkitARM build 560893 bytes (+376).
SHA256 b9a8181c51164589589eacde792f2c52fc8d376dfa296a245085b969f361e9fe.
Existing unused-helper, LVGL unused-variable and RWX warnings.
Diagnostic only: not a complete trusted input boundary; actual
LVGL dispatch, reentrancy, physical origin and reset timing must
be qualified on hardware. Global serial can wrap. No real password
entry, USB change, console contact, installation or activation.
