# R117 - AArch64 diagnostic ELF plan and offline staging

Narrow ELF64 LE AArch64 ET_EXEC parser for the R115 callable image.
Exactly two file-backed PT_LOAD segments in RX/R order; reject wrong
headers, nonmatching physical/virtual fields, unsupported flags, overlap,
truncation, invalid alignments, range overflow and entry mismatch.
The caller supplies the virtual window; no rebase or physical placement.
This parser is not a general ELF loader or an authentication mechanism.
Offline staging validates complete input and capacity before touching an
ordinary writable destination buffer, rejects source/destination overlap,
zeroes gaps and copies segment bytes at their linked virtual offsets.
The caller must own the buffers and keep input stable. No executable
mapping or instruction cache operation takes place.

Local strict GCC host test: 8238 truncated/mutated cases and 4 range/
overlap cases PASS. Real R115 ELF parsed: RX 44720 bytes, R 7264 bytes;
entry 0x100000 in the CI-only virtual map. Byte-for-byte staging into
1 MiB heap buffer and zero-filled gaps PASS. Invalid staging leaves
output untouched. Callable CI extended to run parser against its ELF.
No physical memory reservation, execution, firmware build or deployment.
Prior blocked installation not retried. Hosted CI not checked.
