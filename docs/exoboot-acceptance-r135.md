# R135 - merged branch acceptance and physical read-only baseline

R134 source f9fbdc32c5d30c45c389e63bbd2432accf8ca88a:
all 67 returned push workflow runs completed successfully, including
callable ARM64 run 49014828100 and Linux EFI run 49014826745.
Local devkitARM build with linker maps completed successfully.
Both linked production ELFs are ARM ELF32 EXEC, not AArch64.
Actual output sizes: IPL 111036, uncompressed IPL 136161, Nyx 603405.
IPL SHA256 830d600eff9982bff9e604189e77d3538a71e39ddd1886d11690b6826abe87b0
Nyx SHA256 288e10b09a18a751ea0c7f0ee8450be3ad1d9e88c390444f7a613ef6f9c968f0
Both match R114; therefore this build does not contain the new hosted
A57 execution path. Package unit tests 5/5 pass. Link maps 237859 and
529598 bytes. No new binary distributed or deployed.

Read-only physical baseline: Hoag/T210B01 Exoboot Remote present, slot B
running and confirmed, sequence 9, no trial, both journal hashes match.
This remains the R106 runtime, not R134. PCIe prerequisite mask 252:
LDO1 selector/mode/power-ok, management clock gate, shared reset and
private controller. Link not observed. Physical voltages and reference
clock not measured. No register writes or firmware changes.

Remaining integration gates: actual A57 platform execution and ownership,
recovery, and mixed-license review (see skrillex-firmware-gate.md). The
existing Linux callable test does not resolve those gates. This revision
records acceptance only; no new runtime implementation is claimed.
