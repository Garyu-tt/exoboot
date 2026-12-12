# R95 - B01 UPHY management clock evidence

Parent d0962297. Switchroot xusb-tegra210.c requests uphy_mgmt
before PHY reset release. The B01 clock implementation in
clk-tegra210b01.c (Git blob 961d1f85fd27e9e0eb1ca74af8456fee50a282b4)
repurposes CAR 0x6d0, low eight bits divider, bit 8 gate;
reference initialization requests 102 MHz, not a measured frequency.
Source: https://github.com/CTCaer/switch-l4t-kernel-4.9/blob/linux-dev/drivers/clk/tegra/clk-tegra210b01.c

Add read-only B01 clock capture with two identical raw reads bracketed
by three resource snapshots. Authenticated MA_UPHY_CLOCK (0x20d)
returns chip, flags, board and raw CAR value. No PADCTL access, clock
write, reset transition or voltage change. Host uphy-clock decodes gate
and divider but leaves physical frequency unknown. Experimental BDK
provider now also requires the clock gate bit. Parent clock and actual
clock delivery remain separate qualifications.

Correct R90 host status handling: ML_DENIED=2; ML_BAD_REQUEST=3.
An empty rejection of either type is partial supply evidence, not a
measurement or proof of the cause. Other errors still propagate.
Physical Hoag on revision 48 returned BAD_REQUEST (3) to both supplies
and new clock query; flags 185 unchanged. The active firmware has not
been identified by exact build and new command is not validated there.

Host BDK 131072 admission patterns, 512 gate patterns, 10 capture
faults and success PASS. Link 200 simulated sessions, 48 reads PASS;
Python admin 9 tests PASS. Experimental ARMv4T provider compile PASS.
Full Nyx build PASS, 585813 bytes, SHA256
79c87e2263fa74131ded49a5b9a6b3d7790ad6e976fc7a866bfeb1d27c5dacdf.
Existing compiler/linker warnings remain. Local build only; no deploy,
activation, reboot or physical register writes. Remote CI not verified.
Next qualify the existing update/recovery route and collect actual clock
and supply evidence on firmware that implements these diagnostics.
