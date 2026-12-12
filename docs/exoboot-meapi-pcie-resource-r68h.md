# R68h - read-only PCIe resource diagnostics

Reuse BDK's existing CAR and PMC register definitions and MMIO accessors
(soc/clock.h, soc/pmc.h, soc/pmc_t210.h, soc/t210.h). Shared PCIe/USB PHY
dependencies are documented in the Linux Tegra210 XUSB padctl binding and
driver:
https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/8934827db5403eae57d4537114a9ff88b0a8460f/drivers/phy/tegra/xusb-tegra210.c

Add a read-only backend to sample HIDREV major, PCIe power-gate status,
PEX/AFI clock enables, PEX/AFI/PCIEXCLK reset status, XUSB PADCTL reset
and shared PEX/USB UPHY reset status. Reject unknown SoC major values
before sampling CAR/PMC. Accept two consecutive observations only if
the relevant decoded state matches; this does not establish atomicity,
electrical stability, PHY state or board identity. No writes to registers,
no gated PADCTL/AFI access, no link training, and no DMA.

The Management UI now calls pr_bdk_capture at page construction and
labels the result as a boot snapshot, not a live monitor. Reset bitfield
order (low to high): PEX, AFI, PCIEXCLK, PADCTL, PEX_USB_UPHY.
WLAN remains explicitly unavailable. The physical driver is not ready.
The diagnostic path is retained in the final ELF, unlike earlier offline
modules. Power/clock/PHY control is intentionally not enabled until board
resources, ownership and a recovery procedure are qualified.

Host: 512 status combinations, all 65536 pairs of state masks, unsupported
chips, per-read failure injection, unrelated changes and chip mismatch.
ARM build: 524865 bytes (+824 relative to R68g), pr_capture/pr_bdk_capture
present in linked ELF. Existing unused-function and RWX linker warnings.
Physical MEAPI MA_INFO still reports R37, Route=5, PointerSamples=0,
PowerAllowed=1. This is a real USB observation, not a test of R68h.
No staging, activation or reload; prior R37 activation denial remains
unresolved. Safe R44 unchanged.
