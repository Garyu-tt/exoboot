# R68m3 - B01 PCIe supply evidence

Baseline R68m2 d0e6de79. Following user reboot, MEAPI info returned
Route=1, PointerSamples=0. Read-only PCIe evidence remained identical:
board=3, chip=2, flags=185, clamp_raw=19969, PLLE base=234913026,
misc=25088, aux=100671600. No physical state transition inferred.

References: Switchroot DTS pinned cf785c4c176499b301170d79fe57b77f365b73cd,
tegra210b01-nx-common.dtsi pcie@1003000; kernel xusb-tegra210.c blob
03b740cfeebf4d5053dcc91f8f6675e4befe6add (verified local download).
The B01 PCIe reference supplies map to SD3 and LDO1. The kernel uses
B01-specific lane and PLL initialization; T210 values are not a
substitute. See https://github.com/CTCaer/switch-l4t-kernel-4.9/blob/linux-dev/drivers/phy/tegra/xusb-tegra210.c.

Add authenticated read-only MA_PCIE_SUPPLIES (0x20c) for B01 boards,
five fixed MAX77620 configuration/status register reads, twice
bracketed by three matching CAR/PMC observations. Explicit I2C
return status checked; no arbitrary address, voltage or mode write.
Host decodes configured mode and POK bits using existing BDK
definitions. POK is not a voltage measurement, and the result
cannot establish rail ownership or authorize shared reset changes.
Existing v1 PCIe evidence command unchanged.

Host and AArch64/QEMU stable capture plus 26 fault cases; MEAPI
200 sessions and 48 screenshot reads on each; 58 UI/admin checks.
ARM Nyx 539501 bytes (+640), SHA256
ddff83a96409092d865d8c55da55e428e0f99bbdf4b2e8541d668e5f5ce97f68.
Existing unused-function, indentation and RWX warnings.
Authenticated stage and read-only preflight slot 04 passed.
Activation/reload tool call blocked; no successful activation
receipt. No live supply reading yet, no PMIC configuration writes
or PCIe initialization. Candidate staged; active revision not
independently rechecked after blocked call.
