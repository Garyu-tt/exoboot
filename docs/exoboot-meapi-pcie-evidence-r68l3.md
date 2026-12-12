# R68l3 - authenticated PCIe evidence over MEAPI USB

Physical baseline on DESKTOP-PUHG2PP: Windows PnP enumerated exactly
the Exoboot Remote VID 1209 PID 0001 device. An isolated Python 3.12
venv under build/r68l3-usb-venv installed cached PyUSB 1.3.1 and
libusb-package 1.0.30.1. The existing read-only MEAPI diagnostic
completed HELLO and two ACKs: (0,1,0,1,3), (0,2,0,2,0).
This is live transport evidence, not hardware PCIe or firmware revision
evidence. The installed image was not replaced.

New authenticated management opcode MA_PCIE_EVIDENCE (0x20a):
exact 4-byte body plus existing 32-byte request HMAC; management
channel only, existing challenge/generation/sequence rules.
On success: status OK, A=1 (schema version), B=32 (data bytes),
8 little-endian u32 words:
chip, resource flags, board profile, clamp raw, PLLE base, PLLE misc,
PLLE aux, decoded marker (1 for T210, 0 for B01).
No arbitrary address, MMIO write, PADCTL or PCI aperture access.
Uses the existing stable CAR/PMC capture and board identity provider;
missing provider/unknown board/failed sample denies the request.
Existing request authentication is reused; reply has existing CRC
and generation correlation, not a new cryptographic reply MAC.
This does not prove isolation release, reference clock delivery, or
authorize any reset transition.

Host: tools/exoboot/meapi_admin.py --vid 0x1209 --pid 0x0001
--key <provisioned-host-key-file> pcie-evidence
Returns a strictly validated JSON record. Old firmware is not assumed
to implement the new opcode. The old transport probe does not query it.

Acceptance: C link tests (200 simulated sessions, 48 window reads,
new opcode response framing and wrong channel/unknown opcode denial);
Python admin suite (5 tests, authenticated request encoding, strict
evidence decoding). ARM Nyx: 528817 bytes (+376), callback and BDK
evidence symbols linked. Existing HMAC tests cover shared verifier.
Target-side authenticated end-to-end evidence is not yet tested.
No firmware staging, activation, SD/NAND changes, hardware writes,
or Safe R44 modifications. Existing build warnings remain.
Next: qualify the existing managed update/recovery route, install a
diagnostic candidate through that route, then read live evidence.
