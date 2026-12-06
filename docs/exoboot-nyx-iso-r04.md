# Nyx ISO inventory R04 (#5, #8, #10)
Exoboot Preview -> Inspect ISO. Lists up to eight accepted ASCII-named
ISO files from exoboot/iso/ with a scan cap of 128 directory entries.
Opens files read-only, attaches the FatFs optical adapter and inspects
ISO9660 descriptors. Reports the El Torito identifier, not bootability.
No creation, writes, mounting of guest filesystems or boot execution.
Uses existing SD mount lifecycle and releases only its own mount.
Legacy emuMMC and classic Nyx are unchanged.

CI checks firmware build and existing host tests. Actual SD I/O,
DMA alignment, latency, labels and navigation require physical validation.
