# Media manager R05
The opt-in Nyx preview has separate Inspect ISO and Inspect disks actions.
Both are read-only bounded directory inventories, capped at 128 scanned
entries and eight accepted filenames. ISO status now includes validated
single-sector El Torito BIOS/EFI no-emulation entries. RAW/IMG status means
only valid 512-byte geometry, not a partition or filesystem check. QCOW2
and VHDX are classified by extension and explicitly marked unsupported.
The original emuMMC manager remains reachable unchanged. No creation,
formatting, attachment to a guest, boot or writes. Physical SD/display
validation still required. Firmware build and host regressions are gates.
