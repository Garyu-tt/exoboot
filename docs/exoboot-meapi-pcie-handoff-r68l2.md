# R68l2 - isolation/reference-clock handoff and AFI reset plan

Sources:
- Linux v6.12 PCIe power-on sequence:
  https://github.com/torvalds/linux/blob/v6.12/drivers/pci/controller/pci-tegra.c
- Switchroot PMC driver, blob e5fca15a3f18c69cd6ecf29adf8e2ca77fbd6ae2:
  https://github.com/CTCaer/switch-l4t-kernel-4.9/blob/linux-dev/drivers/soc/tegra/pmc.c
- Switchroot T210 clock driver, blob aabd02f387ae9589554a7392ba63a51d30af8cfa:
  https://github.com/CTCaer/switch-l4t-kernel-4.9/blob/linux-dev/drivers/clk/tegra/clk-tegra210.c

The PMC source explicitly swaps PCIe and VDE remove-clamping command
masks, historically for Tegra2. Do not infer a command mask or
isolation state from BDK POWER_RAIL_PCIE or the observed clamp bit.
No clamp write is added. Independent isolation evidence is required.
PLLE is shared: prefer adoption of an already enabled, locked PLL
with independently verified reference-clock delivery, never change
its configuration during this handoff. B01 remains raw-only.

The portable planner requires exactly PR_POWER_PREPARED, matching
Erista resource and power evidence, independent isolation/reference
delivery, exclusive ownership and recovery proof. A ready plan
contains only AFI reset-clear mask and exact expected before/after
snapshots. PEX and PCIEXCLK remain asserted. No executor is installed.
Confirmation requires matching expected resource state and unchanged
raw clamp/PLLE evidence, including enabled and locked observations.
Neither planning nor confirmation proves physical clock delivery.
The caller must serialize all observations and transitions.

Management invokes the planner with zero proof and shows the
isolation blocker when the controller is prepared. No synthetic
proof, register writes, reset release, PLLE initialization or
hardware power changes. The plan function is linked; confirmation
is tested separately. Host and AArch64/QEMU each pass 262144 plans
(4 accepted) and 16384 transitions, plus invalid evidence cases.
Nyx ARM build: 528441 bytes (+480), existing warnings remain.
No physical Switch update, USB test, SD/NAND changes or Safe R44
changes. Next qualify a real isolation/reference delivery evidence
provider and recovery route before executing an AFI release.
