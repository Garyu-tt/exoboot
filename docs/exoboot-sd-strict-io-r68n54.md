# R68n54 - no automatic replay for registered Nyx SD transfers

Parent 7a5f1ee6. For the existing sd_storage when sd_fs is
registered on drive 0, select a strict transfer loop instead of
the legacy retry/reinitialization loop. Check registration,
mount fence and captured identity before and after each bounded
chunk. Require exact completed count. First failed/partial
transfer or identity loss invalidates the SD identity and returns
failure without replay. Lower-level command/stop handling and
existing write policy are unchanged. Unregistered SD and other
storage retain legacy behavior; no new commands or access routes.

17782 reference transfer cases each native x86-64, AArch64/QEMU
and ASan/UBSan, covering chunk lengths, read/write, each failure
position, error, zero/short/excess completion, identity loss and
invalid arguments. Existing production sd.c/diskio/FatFs fixture
12 cases, diskio 182, FatFs 47 distinct scenarios, visual 27,
routes 34, MEAPI 240 (234 passed, six skipped). CI extended.

Nyx ARMv4T build 570685 bytes SHA-256
127151fd00acd2dbfd01eeb1dfbef137b31641c232f57b9a1e5d1d1fb852fd85.
Existing unused helpers, indentation and RWX warnings remain.
Strict transfer loop tested with synthetic callbacks, not actual
controller. Failed transfers may already have changed media or
buffers; no proof of DMA retirement, hardware durability or
exclusive admission. Sampled presence and cached CID remain
limited. No physical SD test, console contact or installation.
Next: audit remaining admission and retirement contracts before
enabling WLAN writes. Existing USB/update and write policy unchanged.
