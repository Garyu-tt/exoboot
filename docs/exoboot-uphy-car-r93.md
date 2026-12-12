# R93 - B01 CAR sequencer handoff

Parent e8f883cc. Reuse the Switchroot clock provider implementation
from drivers/clk/tegra/clk-tegra210.c, verified Git blob
 aabd02f387ae9589554a7392ba63a51d30af8cfa (GPL-2.0-only).
Source: https://github.com/CTCaer/switch-l4t-kernel-4.9/blob/linux-dev/drivers/clk/tegra/clk-tegra210.c
PADCTL order follows the already pinned R91 xusb-tegra210.c.

New ub_handoff operates on a successful PLL calibration session, not
on a lane-preparation session. Checks manual PLL lock, idle calibration
status and disabled CAR sequence; configures CAR hardware ownership,
reads back, clears the three manual overrides, waits, then enables
hardware sequencing and rechecks lock and configuration. Five writes;
three ordered fences/delays. A failed handoff is latched and cannot be
replayed. Caller must maintain exclusive ownership, same provider,
ordered MMIO, physical qualification, timing and external recovery.

Host GCC PASS: 5 write failures, 5 ignored writes, 3 fence failures,
5 admission/ownership cases, success and replay. R91/R92 regressions
PASS. ARMv4T freestanding compile PASS, text 1972 bytes, data/BSS 0.
Existing CI recipe runs extended tests; remote CI not verified.
No MMIO provider, physical writes, Nyx rebuild or deployment.
Last known physical state remains R92 flags 185, supplies denied.
Next integrate typed BDK provider and lane/calibration/handoff ownership
in one transaction, without treating callback success as link evidence.
