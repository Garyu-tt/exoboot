# AHCI ATAPI command path R16
Optical IDENTIFY PACKET DEVICE and DMA PACKET command decoding through
guest command table and read-only optical SCSI backend. PRDT preflight,
bounded response scatter, actual PRDBC and SCSI sense to ATA error.
Supports short responses and rejects metadata aliases; no physical DMA.
This is a command path, not a second AHCI MMIO port. Port integration,
received FIS, real IRQ, driver negotiation and MMC coverage remain open.
Guest RAM mapping and execution must be serialized by caller.
