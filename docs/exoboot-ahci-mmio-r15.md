# AHCI MMIO controller prototype R15 (#9)
Single synchronous SATA port and command slot. PCI BAR gating, bus-master
check, CLB/FB, ST/FRE, command issue, received D2H FIS, PRDBC, port event
bits, reset and calculated legacy IRQ level. Preflight entire command list,
received FIS area and command payload to reject metadata aliasing.
Host integration fixture exercises PCI -> MMIO -> PRDT -> ATA -> disk.
Not a compliant AHCI controller: global IS derived rather than separately
latched, no timing, COMRESET, NCQ, ATAPI, PIO setup FIS, MSI or actual IRQ
delivery. DMA capabilities in IDENTIFY and OS driver negotiation remain
unresolved. Runtime must register the PCI function, reserve MMIO, serialize
guest execution and deliver IRQ levels. Do not advertise AHCI readiness
or guest OS boot until these are integrated and tested.
