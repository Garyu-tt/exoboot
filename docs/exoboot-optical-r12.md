# Optical command subset R12 (#8, #9)
Read-only SCSI target command handler over the existing 2048-byte optical
slot: TEST UNIT READY, REQUEST SENSE, standard INQUIRY, READ CAPACITY(10),
READ(10/12). Bounds, allocation lengths, missing media, invalid commands
and read errors are checked. Supports zero-padded 12-byte packet commands.
No writes, TOC, MMC feature pages, READ CAPACITY(16), media events, guest
DMA, interrupts or ATAPI/AHCI transport. One serialized initiator.
Not sufficient for an OS optical driver yet; host tests only.
