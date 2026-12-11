# R68n40 - cooperative storage ownership reference

Parent c3dd2370. Per-physical-medium exclusive ownership model
for FAT, USB export, raw I/O, guest and maintenance. File-backed
guest disks share the underlying medium. Read-only raw export
also excludes FAT for coherent snapshots. Claim requires trusted
quiet, flushed, unmounted and present evidence. Generation tickets
reject stale operations; one outstanding operation per owner.
Drain stops new operations; release requires completed I/O and
fresh evidence. Uncertain completion, removal or generation
exhaustion latches FAULT. No forced takeover or reset API.

Audit: SD raw callers include bootloader and Nyx FAT diskio,
emuMMC, BIS cache, HOS, backup/restore, partition manager, USB
LUN via storage pointer and EXR mounted FAT paths. USB gadget
ownership alone cannot serialize these paths. Integrate by
physical medium, not by virtual file or partition; retire caches
and callbacks before handoff. Existing firmware paths unchanged.

2102 cases each native x86-64, AArch64/QEMU and ASan/UBSan:
owner/access/evidence matrix, 50 ownership transition scenarios,
uncertain retirement, removal and generation exhaustion. WLAN
commit 72 cases, visual 27, routes 34, MEAPI 240 tests (234 pass,
6 skipped). CI extended. Trusted serialized model only, not
a physical lock or DMA fence; no target or concurrent execution
qualified. No console contact, firmware build or activation.
Next: offline adapters for mounted FAT and raw export; audit
maintenance reentry before any live integration.
