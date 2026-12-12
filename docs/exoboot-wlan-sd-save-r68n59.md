# R68n59 - WLAN profile save adapter for protected SD sessions

Parent d4010474. Add opt-in wlan_sd_save.h binding existing
WLAN draft transaction to sd_fat_begin/end. Preserve the
generation token and latch context fault on uncertain retirement.
No automatic retry or forced cleanup. Existing write policy
unchanged. Caller must serialize all local filesystem activity
and establish prior raw I/O retirement. No production UI binding.

Extended synthetic 64 MiB integration fixture with three
isolated WLAN scenarios, each exercising occupied-volume refusal,
initial save, update, readback and backup verification, followed
by stale baseline conflict, final sync failure or invalid draft.
Final sync failure is injected during a no-op save so the first
sync is retirement. Verify retained baseline, blocked reacquisition
through the same context and absence of further I/O. No physical
card writes. Tests cover public profile metadata, not credentials.

19 existing mount scenarios plus three WLAN scenario runs each
native x86-64, AArch64/QEMU and ASan/UBSan. FatFs 47 distinct
scenarios, diskio 182, admission 97, management 16, visual 27,
routes 34, MEAPI 240 (234 pass, six skipped). Existing CI script
runs new scenarios. No Nyx rebuild: new adapter is not linked
into a production client. No console contact or installation.
Physical ownership, DMA retirement, power-loss durability and
native WLAN association remain unqualified. GUI Save remains
disabled. Next: audit local UI admission and error-state display
without enabling live writes before qualification.
