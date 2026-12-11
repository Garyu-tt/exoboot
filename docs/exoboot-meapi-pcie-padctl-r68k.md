# R68k - PADCTL MUX and P0 PLL evidence

Sources (GPL-2.0 compatible):
- Linux xusb-tegra210.c at 8934827db5403eae57d4537114a9ff88b0a8460f:
  https://github.com/torvalds/linux/blob/8934827db5403eae57d4537114a9ff88b0a8460f/drivers/phy/tegra/xusb-tegra210.c
- Switchroot kernel driver xusb-tegra210.c, linux-dev, blob
  03b740cfeebf4d5053dcc91f8f6675e4befe6add:
  https://github.com/CTCaer/switch-l4t-kernel-4.9/blob/linux-dev/drivers/phy/tegra/xusb-tegra210.c

The Switchroot driver describes seven T210 and six T210B01 PCIe lanes.
Reject lane 6 and masks containing lane 6 on B01 in the lease checker.
The common MUX register at 0x028 has two-bit function selectors
starting at bit 12 (PCIe x1, USB, SATA, PCIe x4), IDDQ disable bits
starting at bit 1. P0 PLL CTL1 at 0x360 reports lock (15), enable (3),
sleep (2:1), IDDQ (0) and power override (4). Decode these separately;
lock alone does not prove readiness. Compare only the expected WLAN
and active USB3 lane modes, not all inactive lane mux assignments.

The portable sampler requires an exact reference board profile,
ready CAR/PMC prerequisites, two equal reads of both registers,
and unchanged resource observations before, between and after them.
It rejects failed reads, all-ones observations and inconsistent
snapshots, leaving the output unchanged. This is not atomic and
requires externally serialized resource transitions. It does not
prove electrical safety, actual link state, or grant a lease.

BDK uses the existing XUSB_PADCTL accessor. Management explicitly
passes access_qualified=0. No hardware PADCTL read is attempted
until physical bus accessibility and recovery are qualified.
No writes, clock changes, PLL initialization or PHY power operations.
The backend, sampler and decoder are retained in the Nyx ELF.

Host and AArch64/QEMU each passed 20480 MUX patterns, 128 PLL
patterns, resource guard and injected failure paths, 256 board IDs,
13312 lease combinations, 16384 ownership pairs and 3328
revalidations. Nyx ARM build 526945 bytes (+1368); existing
unused-function and RWX linker warnings remain. No Switch update,
hardware USB test or physical measurement. Safe R44 unchanged.
