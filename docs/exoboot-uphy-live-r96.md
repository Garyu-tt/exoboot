# R96 - physical R95 diagnostic acceptance on Hoag

R95 2bbc74bf Nyx (585813 bytes, SHA256
79c87e2263fa74131ded49a5b9a6b3d7790ad6e976fc7a866bfeb1d27c5dacdf)
was copied to the Native frontend on the owner-provided SD card and
verified by readback. Previous active image (538861 bytes, SHA256
c1f6eb0f06556e26ca91c29b9c5b53b9c791c5520fdd9fd02d3b97d71190a102)
was backed up on the host and SD; stock Nyx and IPL hashes unchanged.
After the owner reinserted the card, USB enumerated and authenticated
R95-only clock command returned successfully; protocol revision 48
is not a build identifier. Physical USB/diagnostic acceptance PASS.

Hoag/T210B01, route 0, flags 185 (0xB9), clamp 19969, PLLE base
234913026, misc 25088, aux 100671600, no B01 PLLE decode.
PMIC sample: SD3 96, SD3_CFG 64, STATSD 7, LDO1 10, LDO1_CFG2 195.
SD3 selector 1800000 uV, mode disabled, POK bit true; LDO1 selector
1050000 uV, mode disabled, POK bit false. Switchroot reference LDO1
1000000 uV; this is a selector mismatch, not a voltage measurement.
CAR 0x6d0 raw 0, management clock gate disabled, divider raw 0.
Actual rail voltage, clock frequency, isolation and ownership unverified.
PCIe clocks off, UPHY and private PCIe/AFI/PCIEX resets asserted.

Add host pcie-readiness-full: authenticated info, resource, supply,
clock, repeated resource. Reject differing board/flags and changed
resource sample; no atomicity or authorization claim. Explicit empty
rejections remain missing evidence, not a measurement. Real full
sample succeeded on physical Switch. Python admin 10/10 and readiness
8/8 PASS, including 512 clock gate patterns and negative cases.
Host-only changes, no Nyx rebuild, no physical register writes, no
reboot, no PCIe link test. Remote CI not verified. Next qualify shared
power/clock ownership and electrical/recovery prerequisites before
hardware mutations; do not infer them from selectors or POK bits.
