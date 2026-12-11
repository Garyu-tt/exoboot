# R68n53 - SD mount registration consistency

Parent 4e0f923f. Add exact FatFs registration and readiness queries,
without implicit mount or sync. Nyx sd_mount checks registered
object and current disk status before reporting an existing mount
as ready. Failed immediate mount cleans up its registration.
Nyx legacy deinit unregisters the SD volume even when controller
initialization bookkeeping is false; a guarded unmount refusal
prevents controller shutdown. Checked retirement checks exact
readiness and uses guarded unmount when applicable.

Legacy sd_get_card_mounted still reports bookkeeping, not readiness.
Ordinary unguarded unmount retains legacy behavior; no automatic
conversion of callers to strict retirement. This is not a physical
lock or DMA retirement proof. Explicit raw access and driver retry
paths still require qualification. No USB runtime or update path
changes. WLAN save remains disabled.

New integration fixture compiles actual BDK sd.c, Nyx diskio.c
and repository FatFs with synthetic SD controller callbacks and
a 64 MiB RAM disk. 12 scenarios each x86-64, AArch64/QEMU and
ASan/UBSan: failed mount cleanup, already-mounted fast path,
epoch change, explicit remount, guarded deinit refusal, open
handle and sync failure, checked retirement, observed removal
and stale legacy mount flag. Existing real FatFs 47 distinct
scenarios; SD diskio 182, visual 27, routes 34, MEAPI 240
(234 pass, six skipped). CI extended.

Nyx ARMv4T build 570293 bytes SHA-256
1768ba5d65657235966ef74f4ec6cc65f63875a6352cf2b06ce4e361a9f90600.
Previous unused helper, indentation and RWX warnings remain.
No physical SD test, console contact or installation.
Next: qualify mounted-session driver retry behavior and admission
of legacy raw paths before enabling WLAN profile writes.
