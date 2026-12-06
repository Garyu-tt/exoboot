# EFI PE staging R20
Stage an inspected PE32+ application into a caller-owned nonaliasing
buffer, copy headers/sections and zero-fill gaps. Preferred base or
restricted DIR64 relocation blocks, with bounds, sorted pages,
nonoverlapping relocation targets and directory self-modification rejection.
Imports and TLS rejected. Failure may leave partial staging bytes;
discard them, never publish a failed image. No guest mapping,
section permission enforcement, firmware services or execution.
Synthetic x64 host fixture only.
