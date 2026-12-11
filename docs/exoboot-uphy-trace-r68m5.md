# R68m5 - offline B01 UPHY calibration trace contract

Baseline ff38bd7c. Reference: Switchroot xusb-tegra210.c, blob
03b740cfeebf4d5053dcc91f8f6675e4befe6add, tegra210_pex_uphy_enable.
The driver has B01-specific analog setup and separately observes
PLL calibration, lock and resistor calibration. This revision
models only the order and consistency of normalized observations.
No register addresses, values to write, executor, hardware provider
or new device command are added.

tools/exoboot/uphy_trace.py consumes a recorded JSON trace of up to
six semantic observations, validates B01 identity, monotonically
increasing timestamps and bounded intervals, checks that shared
resets are clear and power is on, and latches the first invalid
phase. The 100ms interval is a conservative offline trace policy
based on the reference polling budget, not a measured hardware
timeout or a complete driver timing specification. A consistent
trace still reports authorization=none, physical_readiness=unverified
and link_state=not_observed. Raw acquisition, analog setup, actual
clock delivery and full PHY bring-up remain outside this component.

Eight unittest methods cover 720 phase permutations, 256 resource
flag patterns, six failed phases, 15 interval boundary cases,
six incomplete prefixes, three board identities and malformed input.
The recorded Hoag resource flags 185 are tested in a synthetic
trace and correctly reported as shared reset asserted; no physical
calibration observation was captured. Tests integrated in CI.

R68m3 activation remains unconfirmed after tool block. No attempt
to bypass or repeat activation, no console contact or firmware
changes in this revision. R68m4 supply interpretation unchanged.
