# AHCI command/PRDT execution R14 (#9)
Decode a single guest RAM command header and table, preflight up to 64
PRDT descriptors, stage/scatter bounded data through a trusted bounce
buffer, invoke existing SATA/ATA/media services, update PRDBC and return
minimal status FIS. DMA READ/WRITE opcodes translate to synchronous ATA
operations; no physical DMA. Reject reserved fields, overlaps with command
metadata, repeated/overlapping buffers, invalid guest permissions, holes,
direction mismatch and inconsistent total size before backend access.
Exact transfer size and 1 MiB cap are experimental limitations.
No PCI/MMIO, port engine, NCQ, ATAPI, interrupt delivery, received-FIS
area or guest scheduling integration. Caller must freeze guest mappings
and execution; no claim of AHCI capability or OS boot. Tests cover actual
guest memory -> PRDT -> SATA -> ATA -> disk chain with synthetic RAM.
