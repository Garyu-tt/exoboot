# ATA media command subset R12 (#9, #10)
Internal synchronous ATA command handler atop virtual media slots:
IDENTIFY DEVICE, READ/WRITE SECTORS (28/48-bit) and FLUSH CACHE/EXT.
512-byte geometry only, LBA capability, no DMA advertised. Bounds, encoded
zero counts, caller buffer size, write protection and backend failures
map to ATA error bits. IDENTIFY includes little-endian words, ATA strings,
LBA capacities and checksum. No hardware taskfile, register timing,
PIO state machine, DMA/PRDT, PCI/AHCI, interrupts, guest memory or OS driver
acceptance. Controller must translate actual taskfile/FIS fields and
validate DMA/guest memory separately. Host tests only.
