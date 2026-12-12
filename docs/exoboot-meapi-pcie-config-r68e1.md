# R68e1 - Tegra PCIe downstream configuration mapping

Reference: Linux pci-tegra.c, tegra_pcie_conf_offset, tegra_pcie_map_bus:
https://github.com/torvalds/linux/blob/master/drivers/pci/controller/pci-tegra.c
Pinned U-Boot candidate for future host port:
https://android.googlesource.com/platform/external/u-boot/+/e25919d3a133b78691b7287db3f461db74be0562/drivers/pci/pci_tegra.c

Adapt the relative address layout, not the MMIO driver. The native helper
maps bus 1..255, slot 0..31, function 0..7 and 4KiB register space to a
relative 4KiB page and offset. Root bus deliberately excluded because
root-port mapping is platform-specific. Read little-endian 1/2/4-byte
aligned values only from supplied immutable captured pages with exact
page identity. Integrates existing R68b endpoint validator for conventional
configuration space. No hardware addresses, AFI programming, configuration
writes, bus enumeration, BAR assignment, DMA or radio access. No driver
code imported. A qualified backend still needs board mapping, host/PHY
initialization and verified safe configuration transactions.

C test covers 1,044,480 BDF/extended-page combinations plus bounds,
captured reads, absent endpoint and bus-master rejection. ARM compilation,
no runtime caller. Synthetic fixtures only; not evidence of hardware
operation. Production firmware and Safe R44 are not deployed or modified.
