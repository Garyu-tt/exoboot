# Dual-port AHCI prototype R17
Two independent synchronous MMIO ports (disk and removable optical drive),
one slot each, common PCI BAR, aggregate interrupt level, separate received
FIS/PRDBC and optical sense state. Protects active peer command list and
received FIS memory against command table and payload aliasing. Commands
are serialized; guest mappings are immutable during execution.
Host fixture exercises both ports and cross-port rejection. The existing
single-port runtime adapter remains unchanged until explicit integration.
No real guest OS, AHCI compliance, firmware boot, hardware DMA or IRQ
delivery is claimed. No hotplug or NCQ. Optical drive exists without media.
