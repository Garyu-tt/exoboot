# R68b - PCIe host port preparation

Reuse candidates (source references, no imported driver code):
- U-Boot: https://android.googlesource.com/platform/external/u-boot/+/e25919d3a133b78691b7287db3f461db74be0562/drivers/pci/pci_tegra.c
- Linux: https://github.com/torvalds/linux/blob/master/drivers/pci/controller/pci-tegra.c
- Tegra210 PHY: https://android.googlesource.com/kernel/common/+/c5d6c45e90c49150670346967971e14576afd7f1/drivers/phy/tegra/xusb-tegra210.c

U-Boot preferred as bootloader reference; Linux for cross-checking. Pin
specific revisions and review licensing before importing any code. Device
tree and board integration must be qualified for each Switch revision.
BDK already has PCIe clock/reset IDs, power rail enum, IRQs and UPHY reset
identifiers, not an actual host driver. Do not infer working rail or lane
configuration from those definitions. Port dependency inventory:
- Board resources: verified board/SoC, lane assignment, clocks, rails,
  reset and PHY ownership, shared USB PHY constraints.
- Host: configuration access, bus resource windows, link training, bounded
  timeout and error recovery. No physical address assumptions in R68b.
- Device: identity and capability validation before any driver binding.
- DMA: independently validated memory isolation, lifecycle and cache
  coherency before any bus-master enable. No DMA enable in R68b.
- FullMAC: firmware/NVRAM compatibility and permitted distribution,
  regulatory data, asynchronous transport and R68a scan ABI.

R68b implements a portable C validator for a synthetic 256-byte PCI
configuration snapshot. Extract identity and capability offsets, reject
absent/non-network/non-endpoint devices, active bus mastering, invalid
capability pointers, loops, duplicate known capabilities and non-endpoint
PCIe type. Output is committed only on success. This is not a complete
PCI specification validator: no BAR sizing, resource assignment, extended
capabilities, MSI programming or DMA access. The supplied snapshot must
be immutable; no MMIO accessor, enumeration or actual hardware reads.
The module is compiled for ARM but not called in production; linker may
discard it. No live device changes. Next: board-specific source mapping
and qualified platform backend. Safe R44 unchanged.
