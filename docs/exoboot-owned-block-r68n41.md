# R68n41 - ownership-aware block adapter

Parent 13f4b833. Reuse exo_block ABI with storage_owner generation
tickets. Byte spans must be aligned and within the attached medium.
Each backend read/write/flush requires a live ticket and exclusive
operation slot. Retired errors return I/O failure; uncertain or
unknown completion quarantines the medium. No hidden retry.
Read-only block flush is an ABI no-op, not proof of ownership.
Caller supplies fresh, nonaliased contexts and trusted tickets
bound to the correct physical medium. Supervisor owns flush,
drain, unmount, release and evidence. No automatic takeover.

56 cases each native x86-64, AArch64/QEMU and ASan/UBSan:
five owner classes, read/write rights, sector sizes, bounds,
reentry, stale tickets, completion outcomes and data continuity
in a FAT-labelled -> guest-labelled -> USB-labelled handoff of
one synthetic memory-backed disk. Actual FatFS and USB driver
code are not called by this fixture. Previous storage owner
2102, WLAN commit 72, visual 27, routes 34 and MEAPI 240
(234 passed, six skipped) pass. CI extended.

No physical DMA retirement or concurrent caller safety qualified.
No changes to live FatFS, USB gadget, SD/eMMC drivers or Nyx.
No firmware build, console contact, installation or activation.
Next: qualify the mounted filesystem session adapter and the
real storage lifecycle before enabling any GUI save path.
