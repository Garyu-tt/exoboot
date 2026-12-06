# EFI filesystem execution R39
Bind Simple File System on the existing boot device handle. The ISO
fixture remains open through guest execution, retaining the El Torito
FAT view and distinct scratch buffers. Guest resolves SFS, opens volume,
opens its own fallback executable, reads four bytes, verifies MZ and
closes both handles. Reference/native AArch64 regression. Only the two
fallback names and read-only file access are supported. No arbitrary
directory access, GetInfo, writes, full OS boot or physical deployment.
Media binding precedes other optional bindings when composed.

Acceptance: require the dedicated filesystem workflow and firmware/wire
workflow on this PR head; a missing CI result is not acceptance.
