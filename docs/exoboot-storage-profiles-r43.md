# R43 - storage profiles

Common development remains on ui/obsidian-remote-r01. The native and safe profiles share IPL, Nyx, Skrillex integration and MEAPI. Keep profile-specific policy isolated in exoboot/core/storage_profile.h; merge shared fixes in both.

- profile/safe-emummc: use SD/emuMMC and virtual disk images by preference. The shared BDK block-write API rejects any non-SD controller before DMA; physical eMMC reads are allowed for backup and diagnosis. Built-in HOS launch requires emuMMC and non-stock configuration.
- profile/native-emmc: existing storage functionality remains enabled, including the physical eMMC through its existing drivers. No new destructive write capability is introduced. Native OS storage support and future custom partitioning must be qualified independently; preserve stock data by default unless the owner explicitly authorizes changes.

Scope: preboot BDK block-write API and built-in HOS launch only. Not a hardware write-protect fuse or a sandbox for external payloads, OFW reboot, or guest OS drivers. Direct stock reboot is deliberately retained as an independent exit path. eMMC metadata commands and other direct controller paths are not exhaustively audited. Safe profile is not a guarantee of zero physical NAND activity. A physical backup, independent recovery path and explicit target selection are prerequisites for destructive storage testing. Do not install these variants or modify the console merely to build them.

The R43 milestone is split into profiles first; hardware watchdog work remains pending. Both profiles inherit R42 opt-in boot journal limitations. Build and test them separately.

Use matching IPL and Nyx from the same profile. Existing SD paths and R41 backup selection are shared; a native Nyx or native backup loaded by a safe IPL would not inherit its policy. Isolated profile-specific boot paths and guest enforcement remain future work.
