# R68c - native WLAN platform qualification lifecycle

BDK audit: pmc_domain_pwrgate_set in bdk/soc/pmc.c, generic clock_enable
and clock_disable in clock.h, PCIe and UPHY reset identifiers, existing
USB PLL management in bdk/usb/xusbd.c. These are reusable primitives, not
proof of correct WLAN board configuration. The shared PHY/rail ownership
and board-specific sequence remain unqualified.

The new freestanding C module accepts trusted observations of board identity,
exclusive resource ownership, preservation of USB, thermal qualification,
power, clock, PHY and link readiness, and disabled DMA. Evidence dependency
ordering is a validation rule, not a hardware initialization recipe.
A complete snapshot yields READY in the model only. Loss of evidence,
qualification timeout, stale READY observation or unconfirmed release
latches FAULT. Release completion requires separate restoration and DMA
drain evidence; a successful release advances epoch. No automatic recovery
or reclaim. Time values are monotonic unsigned millisecond samples and
must be serviced within one clock wrap. Two/one second bounds are lab
policy, not measured Tegra initialization timings.

Host C tests exhaust 1024 evidence masks and exercise loss of every bit,
timeout, stale epochs, wrap and release failure. Native ARM compilation
included in Nyx build; no runtime call or hardware register access.
No PCIe initialization, GPIO change, clock/power toggle, DMA, firmware
load or physical deployment. FullMAC transport implementation remains
dependent on a qualified platform backend. Safe R44 unchanged.
