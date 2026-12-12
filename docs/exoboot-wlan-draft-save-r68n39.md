# R68n39 - WLAN draft save coordinator

Parent 7e43328c. Connect the public metadata draft model to the
existing wp_save transaction via a reference storage claim/release
contract. Reject invalid drafts, invalid sources and pending removal
confirmation before filesystem access. Busy claims perform no I/O.
Release every successful claim after the synchronous transaction.
Update the draft baseline and source only on successful save; retain
backup source on a recovered no-op. Preserve draft on conflicts/errors.

Audit: usb_session.h arbitrates gadget ownership (UMS/HID/REMOTE/
PASSIVE), not filesystem ownership. usb_gadget_ums.c mounts then
unmounts SD before raw LUN access; EXR also accesses mounted FAT.
A USB owner/phase check alone is not proof of exclusive access.
Future real backend must exclude all conflicting raw and local I/O,
including reentrant maintenance, throughout the claim. This adapter
does not change USB ownership or any firmware/remote update path.
GUI save remains disabled; no physical SD or console operations.

72 transaction cases on each native x86-64, AArch64/QEMU and
ASan/UBSan, including 10 new coordinator scenarios. Existing
27 visual/source and 34 route tests pass; MEAPI 240 tests,
234 passed and 6 skipped. No firmware build in this revision.
Next: inventory SD/FAT owners and qualify a real shared arbiter.
