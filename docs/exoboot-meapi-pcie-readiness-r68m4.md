# R68m4 - offline B01 resource and supply interpretation

Baseline R68m3 ae8a3146. The staged firmware activation was blocked
in R68m3. This revision does not retry activation, contact the target
or introduce a new device command. It adds an offline host report
using previously recorded JSON evidence; no firmware change.

Pinned Switchroot DTS cf785c4c176499b301170d79fe57b77f365b73cd:
kernel-dts/nx-platforms/tegra210-odin-pmic.dtsi and
tegra210b01-nx-pmic.dtsi. SD3 nominal 1.8 V on both. LDO1 vdd-pex
is 1.05 V on T210 and 1.00 V on B01. Existing BDK max7762x.c
contains a generic 1.05 V LDO1 default. The B01 reference is not
a live voltage measurement or a recommendation to change voltage.

Report validates board, chip, resource flags and raw evidence.
Optional supply evidence must agree with resource identity and
flags; agreement does not guarantee sample atomicity. Selector
calculation uses BDK steps and range limits; decoded setting is
not measured rail voltage. Recompute mode and POK from raw data
rather than trusting predecoded fields. Distinguish missing sample,
observed reset/clock state and unverified physical prerequisites.
Never grants authorization or claims a PCIe link. No new provider.

Tests: 7 unittest methods, 256 resource flag combinations, 64 mode/
POK combinations, 16384 selector combinations, 14 malformed inputs
plus nominal and no-hardware-claim cases. Added to CI.
Replay of recorded Hoag flags 185 reports UPHY and private resets
asserted, private clocks off, missing supply sample, isolation,
reference clock, shared ownership and recovery unverified.
No live supply sample; activation still unconfirmed. The actual
B01 UPHY initialization remains unimplemented. No PMIC changes.
