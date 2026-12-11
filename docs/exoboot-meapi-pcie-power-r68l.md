# R68l - controller power preparation transaction

Reference: Linux v6.12 drivers/pci/controller/pci-tegra.c,
tegra_pcie_power_on/off:
https://github.com/torvalds/linux/blob/v6.12/drivers/pci/controller/pci-tegra.c
and BDK soc/pmc.c pmc_domain_pwrgate_set, clock.h set/clear aliases.
The Linux driver holds resets asserted and handles regulators, domain
power, clamps, AFI and reference clocks. BDK also documents non-CCPLEX
power sequencing as TODO. R68l models only a preparation subset, not
the full Linux sequence or a hardware-qualified sequence.

The portable transaction accepts only a cold, exclusive controller:
power and both clocks off, all three private resets asserted, shared
PADCTL/UPHY resets deasserted. Requires caller evidence of board,
supplies, exclusive ownership, recovery and shared resource preservation.
The action ABI models power ungate, AFI clock enable, PEX clock enable;
all resets stay asserted. Each action requires exact readback within
1..64 polls. Reverse order releases the three resources. A definite
rejection with unchanged readback permits rollback of confirmed steps.
An ambiguous action, changed snapshot, read failure or timeout freezes
the session as uncertain: no automatic retries or additional writes.
The same serialized provider/context must be used for release.
Caller must preserve the session and independently recover uncertain
state; clearing it is not a recovery procedure.

No physical apply provider is installed. Supply, clamp, clock ordering,
PLLE, lane/PLL setup and reset release require separate qualification.
Management only identifies a cold controller and displays writes disabled.
The diagnostic symbol pr_power_is_cold is linked; unused transaction
functions are removed by section GC. No shared USB operations.

Host and AArch64/QEMU each passed 4096 initial states, 32 proof masks,
130 delayed round trips, 41 fault cases. Existing R68k host tests pass.
CI includes the new test. Nyx ARM build: 527065 bytes (+120).
Existing unused-function and RWX warnings remain. No physical test,
firmware activation, SD/NAND writes or Safe R44 changes.
