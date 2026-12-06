# SATA command FIS bridge R13 (#9)
Conservative Register H2D parser for existing ATA PIO-style command subset:
IDENTIFY, read/write sectors (28/48-bit), flush. Decodes address/count,
direction, bounded transfer (1 MiB), and emits minimal D2H status/error FIS.
No guest memory pointers, NCQ, DMA commands, ATAPI, actual IRQ delivery,
taskfile residuals, command slots or MMIO registers. Trusted bounce buffers
only. Tests connect actual FIS parser to ATA and virtual disk services.
A real AHCI controller additionally needs DMA command support and matching
IDENTIFY capabilities, PCI/MMIO, validated PRDT and guest memory, state
machine and IRQ semantics. Do not advertise AHCI readiness yet.
