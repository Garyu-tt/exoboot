# FAT boot reader R20
Read-only FAT12/16/32 geometry and short-name directory traversal for
EFI/BOOT/BOOTX64.EFI or BOOTAA64.EFI. Bounded directory scan and file size,
fragmented chain reads, bad/free/reserved clusters and exact EOC checks.
No LFN, filesystem mutation, FAT mirror comparison or full consistency
verification. Caller provides immutable source and disjoint scratch.
Synthetic FAT12 regression only; FAT16/32 real media coverage pending.
No EFI execution.
