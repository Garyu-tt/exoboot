# R68i - PCIe PHY ownership and preflight

R68h provides a read-only CAR/PMC snapshot. R68i adds a portable
preflight and single-lane software lease. This is not PHY power-on,
PLL initialization, link training, or hardware resource arbitration.

Reference: Linux Tegra210 XUSB PADCTL shared UPHY implementation and
PCIe host controller power/clock/reset sequencing:
- https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/8934827db5403eae57d4537114a9ff88b0a8460f/drivers/phy/tegra/xusb-tegra210.c
- https://github.com/torvalds/linux/blob/master/drivers/pci/controller/pci-tegra.c

The existing BDK USB driver also configures XUSB PADCTL and controls
its reset. Do not toggle PADCTL reset, shared PEX/USB UPHY reset, PLL,
or lane mux while MEAPI owns USB.

The software lease is zero-initialized, caller-owned, and must have
a single serialized instance per resource domain. It accepts only
one PCIe lane from a verified board topology, rejects overlapping
PCIe and USB masks, unknown silicon, invalid flags, missing board
or PLL proof, shared resets, missing controller power/clocks, and
asserted controller resets. Revalidation checks current observations
against the acquired snapshot and ownership masks. Release clears
software state only. Identical observations cannot rule out transient
hardware changes. Caller-supplied proof flags are not a hardware probe.
No actual topology or PLL proof provider is installed in R68i.

Management uses pr_phy_controller_check to show a CAR/PMC preflight
blocker or state that board/PLL verification is missing. WLAN remains
unavailable. Only the diagnostic function is reachable in Nyx;
the linker removes unused software lease functions until a caller
with verified board topology exists.

Independent host and AArch64/QEMU: 14336 combinations, 14 accepted,
16384 lane ownership pairs and 3584 snapshot revalidations per target.
Existing CAR/PMC regression: 512 combinations and 65536 transitions.
ARM Nyx build: 525097 bytes (+232); pr_phy_controller_check linked.
Existing unused-function and RWX linker warnings remain.

No USB transport activation, firmware installation, NAND/SD writes,
or physical PCIe/PHY changes. Safe R44 not modified. Next: identify
board-specific lane assignments, implement read-only PLL/mux evidence,
then qualify exclusive controller power/clock sequencing with bounded
waits and a separately tested USB recovery path before physical writes.
