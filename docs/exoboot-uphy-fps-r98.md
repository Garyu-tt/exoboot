# R98 - PMIC FPS and shared supply qualification

Switchroot pinned B01 Vali power tree assigns SD3 to LCD, audio,
SDMMC, several IO domains and USB as well as PCIe. LDO1 also serves
XUSB/XUDC and PLL supplies. Neither is a private PCIe rail.
Linux v6.12 max77620-regulator.c, Git blob
7bc87d8e9f686651067b443c06d0791557e1d1e6, explicitly treats
FPS-controlled regulators differently from direct mode control.
Consequently the R96 mode field zero does not prove physical power off.
The SD3 POK bit was true despite that mode; actual rail voltage and
FPS ownership remain unverified. No regulator writes are justified.

Add fixed authenticated MA_PCIE_FPS (0x20e) for SD3 and LDO1 FPS
source/slot registers plus three FPS configuration registers. Read
all five twice, bracketed by three matching B01 CAR/PMC snapshots.
Host pcie-fps distinguishes sequencer vs direct control and reports
raw configuration without claiming actual enabled state. Existing v1
supply diagnostics retained; physical_enabled stays unknown.

Host: 26 FPS capture faults plus stable sample PASS; 256 FPS values
for both rails; admin 11/11, readiness 9/9, 200 link sessions, 48
screenshot reads PASS. R97 lease and R95/R94 admission regressions
PASS. Nyx ARMv4T build PASS, 586293 bytes, SHA256
A7A1CCEFD1A3D42915C4843539C0CB89E16A6189CAC5F0A2B620ADD3FB6B0F2E.
Existing linker RWX warning remains. Physical USB still enumerated.
No deployment, new live FPS sample, voltage change or reset operation.
Remote CI not checked. Next collect live FPS config with the new image
through a supported update route, qualify shared rail consumers and
independent recovery before deciding whether any rail needs adjustment.
