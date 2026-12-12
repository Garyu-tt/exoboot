# R92 - B01 PCIe and XUSB lane preparation

Parent 93baaf97. Reuse the PCIe and USB3 analog lane tables and
RX idle threshold adjustment in Switchroot xusb-tegra210.c, verified
blob 03b740cfeebf4d5053dcc91f8f6675e4befe6add. Reference board routing
from tegra210b01-nx-common.dtsi, commit cf785c4c176499b301170d79fe57b77f365b73cd.

Lane 0 PCIe x1; lanes 2/3 PCIe x4; lanes 1/4/5 XUSB. Unused
ports retain their reference mux assignments. No mux writes. New
ub_prepare_lanes callback routine validates the full six-lane mux
before each write and at completion, preserving other CTL1 bits.
33 XUSB and 6 PCIe writes in upstream lane order. Caller must own
all lanes, ensure PLL idle, serialize access and quiesce all affected
consumers, including USB3. No ownership inferred from mux. Session
is single-use after admission, stops at first failure, and requires
external recovery after a partial sequence. R91 calibration remains
separate and must follow successful lane preparation. No MMIO provider.

Existing CI recipe exercises extended test: 4096 mux patterns,
39 write fault injections, 39 mid-sequence/final mux changes,
ownership denial and replay. R91 regression PASS. ARMv4T freestanding
compile PASS; object 2648 bytes, text 1384 bytes, no data/BSS.
Remote CI not checked. Fresh physical MEAPI readiness: Hoag, revision
48, route 4, flags 185; supplies denied status 3, link not observed.
No device write, mux change, firmware rebuild, activation or reboot.
Next CAR hardware sequencer handoff and qualified provider integration.
