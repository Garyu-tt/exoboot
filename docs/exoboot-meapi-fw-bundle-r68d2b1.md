# R68d2b1 - firmware bundle compatibility gate

Native offline exact-match validator, not a loader. Explicit trusted manifest
pins board identifier, chip/revision, PCI identity and capability offsets,
and byte length/digest of firmware, normalized NVRAM and regulatory data.
All three blobs mandatory for this lab profile; limits 4 MiB, 64 KiB and
256 KiB respectively, not universal hardware specifications. Reuses R68d2a
NVRAM structural validator. SHA-256 callback required; no new cryptographic
algorithm. The callback unit-test double is NOT SHA-256. Production digest
provider, manifest provenance/signature, immutable buffers and verified
hardware identity still require independent qualification. No real manifest,
chip ID assumptions, hardware reads, firmware files or regulatory settings
included. Digest equality does not prove RF safety or compatibility by itself.
No device access, DMA or register actions. ARM object built, no runtime caller.
Tests cover exact identity, all 768 digest-bit mismatches, lengths, invalid
NVRAM even with matching digest and callback failure. Safe R44 unchanged.
