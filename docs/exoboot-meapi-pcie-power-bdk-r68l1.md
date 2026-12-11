# R68l1 - BDK controller power adapter and PLLE evidence

References:
- Linux v6.12 Tegra PCIe controller and PMC:
  https://github.com/torvalds/linux/blob/v6.12/drivers/pci/controller/pci-tegra.c
  https://github.com/torvalds/linux/blob/v6.12/drivers/soc/tegra/pmc.c
- Linux v6.12 Tegra210 PLLE register definitions and clock implementation:
  https://github.com/torvalds/linux/blob/v6.12/drivers/clk/tegra/clk-tegra210.c
  https://github.com/torvalds/linux/blob/v6.12/drivers/clk/tegra/clk-pll.c
- Existing BDK soc/pmc.c, soc/pmc.h, soc/pmc_t210.h and soc/clock.h.

The exact-state action planner maps six R68l operations to the existing
PMC PCIe power-domain primitive and CAR PEX/AFI clock set/clear aliases.
All private controller resets remain asserted; all shared reset bits
must remain clear. The action planner never accesses hardware. Unknown
state or action leaves output unchanged.

The experimental BDK adapter reuses pmc_domain_pwrgate_set and the
existing write-only CAR aliases. A failed power-gate operation has
unknown outcome. This is only a controller preparation subset; no
clamp removal, PLLE configuration, reset release, pad mux, or PHY
initialization is implemented by this adapter. The experimental writes
are excluded from the normal build; no production caller invokes the
provider. Compile-only qualification of the experimental ARM object
does not authorize running it. Linux and BDK ordering and board
regulator requirements still need reconciliation and physical testing.
A shared USB/PCIe PLL must not be reconfigured without ownership and
recovery qualification.

Read-only diagnostics use BDK PMC CLAMP_STATUS and CAR PLLE BASE,
MISC and AUX. Samples are read twice, bracketed by three matching
resource snapshots. All-ones and changed values are rejected. On T210,
decode PLLE enable bit 31, lock bit 11, AUX sequencer bit 24 and raw
clamp-status bit 3. The clamp bit is not proof of isolation release,
and a PLL lock bit is not proof of stable reference clock delivery.
For B01 retain raw register values without assuming T210 bit semantics.
Management displays reference-clock evidence, not WLAN availability.
No writes to registers are performed by the diagnostic path.

Host x86-64 and AArch64/QEMU each passed 32768 planner cases (12
accepted), 8192 evidence cases and 26 failure injections. The normal
ARM Nyx image links pr_bdk_power_evidence and pr_power_capture_evidence
and is 527961 bytes (+896). The experimental ARM adapter also compiles
separately with -Werror. Existing build warnings remain.
No firmware activation, USB session test, physical measurement, SD/NAND
writes or Safe R44 changes. The next gate is a qualified isolation and
reference-clock sequence with readback and an independently tested
recovery route, not PCIe link training yet.
