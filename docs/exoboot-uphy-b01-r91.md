# R91 - B01 PEX PLL calibration core

Parent bf1c4940. Port the B01 shared PEX PLL analog table and manual
calibration sequence from Switchroot xusb-tegra210.c, verified source
blob 03b740cfeebf4d5053dcc91f8f6675e4befe6add, GPL-2.0-only.
Source: https://github.com/CTCaer/switch-l4t-kernel-4.9/blob/linux-dev/drivers/phy/tegra/xusb-tegra210.c

The typed callback module executes the four B01 analog configuration
words, reference clock setup, CAL start/stop, PLL lock and RCAL
start/stop. Each poll is bounded by 10000 ten-microsecond waits;
actual elapsed time also depends on provider latency. Stop at first
failure, unlike upstream log-and-continue behavior. A started session
cannot be replayed. The caller owns synchronization, board identity,
resource qualification, fault quarantine and recovery. The ready
callback must attest these conditions throughout the transaction.

Manual overrides remain asserted on success: CAR hardware sequencer
handoff, board-specific lane initialization, reset, and electrical
prerequisites are not implemented by this module. No MMIO provider,
production caller, Nyx link or device activation. A callback success
is not evidence of a physical PLL lock. R90 showed flags 185 and supply
diagnostic denied; these remain the last known physical observations.

Host GCC -Werror: success, replay rejection, 18 injected write failures,
5 poll timeouts and 3 admission failures passed. Freestanding ARMv4T
Thumb compile with devkitARM -Werror passed, object 2012 bytes.
CI recipe added; remote CI not verified. No hardware writes or firmware
change. Next integrate board-specific lane setup and CAR sequencer
handoff, then qualify the physical provider and recovery path.
