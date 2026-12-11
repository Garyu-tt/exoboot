# R68g - Tegra outbound AFI window preparation

References:
- U-Boot pci_tegra.c, tegra_pcie_setup_translations, revision
  7fb5dfba06d7338cc1871152708935388d3b80fa:
  https://git.ti.com/cgit/u-boot/u-boot/tree/drivers/pci/pci_tegra.c?id=7fb5dfba06d7338cc1871152708935388d3b80fa
- Linux pci-tegra.c, tegra_pcie_map_bus (pinned reference):
  https://android.googlesource.com/kernel/common/+/85547bc08516b2b13a136746e199c3df638c9521/drivers/pci/controller/pci-tegra.c

Adapt outbound AFI BAR layout and dynamic configuration page arithmetic,
reuse R68e1 mpc_locate. No upstream driver copied verbatim.
ma_plan_build describes config, IO, prefetch and non-prefetch windows
and leaves unused BARs zero. Requires a 4 KiB configuration aperture,
nonempty aligned disjoint ranges, 32-bit identity-mapped memory, and
a conservative 64 KiB maximum IO aperture. Rejects address overflow.
This deliberately narrow policy is not a general PCI allocator.
ma_config_access calculates the FPCI selector and AXI address for one
non-root configuration access. The future backend must serialize selector
changes and accesses, handle errors and verify board-specific resources.
The plan is descriptive only; not permission to apply register writes.

Host test: 1,044,480 mappings plus malformed, overlapping and overflowing
ranges and atomic output rejection. Added to existing GitHub host CI.
ARM object compiled; Nyx linked at 524041 bytes (existing RWX warning).
No production caller. Synthetic addresses are not Nintendo Switch resources.
No MMIO, resource assignment, PCIe link training, DMA, MSI, firmware loading
or radio operation. No deployment; Safe R44 unchanged.
