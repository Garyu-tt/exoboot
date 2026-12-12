# Exoboot Obsidian — physical qualification (R12)

Status: **NOT RUN on physical hardware**. Do not mark tests passed from host CI.
Record exact payload and frontend SHA-256, source revision, console model/SoC,
SD card, display mode and controller connection before testing.

## Safe preparation

Use an expendable or backed-up SD installation with compatible modules and
resources. Use the CI hardware kit, verify its SHA256SUMS, and copy only
bootloader/sys/exoboot-nyx.bin to the test SD. Inject exoboot-payload.bin with
the existing compatible boot method. Do not flash a modchip, overwrite stock
update.bin or change eMMC/emuMMC partitions for this visual qualification.
Temporarily move aside an existing Exoboot update payload on the test SD if
necessary to prevent an unexpected version change. Keep the old SD backup
and known-good payload ready for rollback.

## Record each outcome: PASS / FAIL / BLOCKED / NOT RUN

| ID | Test | Required outcome |
| --- | --- | --- |
| H01 | Boot payload with VOL- | Correct splash orientation; no hang; menu reached |
| H02 | EZ Mode | Four metrics, no clipped text, real sensor changes |
| H03 | Nine navigation tabs | All reachable with touch; no overlap |
| H04 | D-pad / A / B | Focus visible, target correct, native activation and safe back |
| H05 | Stick then touch | Pointer and touch work; stale focus clears |
| H06 | Held confirm / modal | No accidental activation of another control |
| H07 | Setup | Read controls and open/cancel settings; no unintended save |
| H08 | Hardware and tools | Read-only diagnostics; warnings visible |
| H09 | USB read-only | Host sees test SD; write rejected; safe eject |
| H10 | Virtual inventory | Read-only inspect test image; unsupported actions disabled |
| H11 | Recovery | All non-writing routes reachable; return to EZ |
| H12 | Capture | BMP/EXR export on test SD; verify file dimensions/format |
| H13 | Reboot / shutdown | Cancel first; then intentional reload and power off |
| H14 | Text fallback | With frontend absent on spare SD, usable recovery console |
| H15 | Autoboot countdown | Custom splash and VOL- interruption work with known-good entry |

Collect screenshots from EZ, Boot, Setup, Hardware, Tools, Virtual, USB,
Recovery and one confirmation dialog. Compare against CI boot frames only
for the boot logo, not LVGL pages. Record any truncation, misalignment,
unresponsive controls or regressions. Never infer storage-write readiness
from this checklist. Backup, restore, partitioning and actual OS boot
require separate opt-in qualification with disposable media.
