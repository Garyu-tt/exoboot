# R68n42 - mounted filesystem session reference

Parent 05a103ef. Compose physical storage ownership and the
WLAN draft transaction with a trusted synchronous filesystem
backend. Claim before mount; retain ownership through flush
and unmount; release only with fresh retirement evidence.
Mount/flush/unmount failure or missing final evidence quarantines
the medium. Other owners cannot acquire it. No automatic reset.

Change draft storage release callback to return success/failure.
Report WD_UNCERTAIN for quarantine or failed retirement; preserve
baseline and source even if the new file may already be visible.
Revalidate before any subsequent save. Busy claims perform no
file operations. No changes to credential or live network state.

78 transaction scenarios on each native x86-64, AArch64/QEMU
and ASan/UBSan, including six new session scenarios. Actual
WPF1 transaction code runs against mock FAT functions; these
assert mounted ownership throughout the transaction. Covers
success, conflicting USB owner, mount/flush/unmount errors and
missing release evidence. Visual 27, routes 34, MEAPI 240
(234 passed, six skipped). Existing CI runs the expanded suite.

Trusted backend must serialize all filesystem calls, retire handles,
flush caches, unmount, and provide real physical retirement evidence.
No actual FatFS mount, SD driver integration, DMA qualification,
firmware build, console contact or installation. GUI save remains
disabled. Next: qualify real filesystem backend and exclusion
of other SD users before binding the editor.
