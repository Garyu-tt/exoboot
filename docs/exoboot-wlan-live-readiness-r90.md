# R90 - live Hoag PCIe readiness collection

Parent dd20b7b4. On 2026-12-12 the physical Exoboot Remote USB device
1209:0001 was enumerated. MEAPI HELLO and two diagnostic requests
succeeded. Existing provisioned host authentication succeeded. Info
returned revision=48, route=4, pointer_samples=0, power_allowed=1;
this does not identify the exact running Nyx build or grant PCIe access.

Authenticated PCIe evidence: board=3 (Hoag), chip=2 (T210B01), flags=185,
clamp_raw=19969, plle_base=234913026, plle_misc=25088,
plle_aux=100671600, decoded=0. Supply request returned (3,0,0).
No cause inferred from denial. No link or live DMA observed.

Add host-only pcie-readiness command to collect info, resource evidence
and optional B01 supplies in one authenticated session; reuse the R68m4
report. Only a well-formed empty explicit supply denial is represented as
partial evidence. Other rejection, malformed payload and transport
failure propagate. No automatic retry, no additional device opcode.

Hardware acceptance: new command succeeded once against the console,
returned the above resource sample and supply_status denied, status 3.
It reported UPHY/private resets asserted, PCIe/AFI clocks off, electrical
isolation, reference clock, shared resource ownership, recovery and
supply sample unverified. Authorization none; link not_observed.

Host checks: admin 8 unittest methods PASS, readiness 7 PASS. No firmware
build, deployment, activation, reboot, register writes or SD/NAND change.
Prior blocked activation not repeated. Next qualify the existing recovery
route and obtain valid live supply evidence on supporting firmware;
B01 UPHY, PCIe enumeration, firmware download and DMA remain unqualified.
