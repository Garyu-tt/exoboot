# EFI application metadata R19 (#8)
Conservative in-memory PE32+ inspector for x64 and ARM64 EFI applications.
Checks target machine, subsystem, header and section extents/alignment,
nonoverlapping raw and virtual ranges, executable file-backed entry and
bounded image size. Rejects drivers, PE32, unsupported alignment and
malformed files. No image loading, relocation, imports, certificate
validation, Secure Boot, UEFI services or execution. Metadata check only.
Synthetic host tests cover both architectures and malformed files.
