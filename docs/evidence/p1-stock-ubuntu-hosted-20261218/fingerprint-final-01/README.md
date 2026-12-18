# Natural hosted F3 stop: executable fingerprint attribution

This compact checkpoint copies exact result and attribution receipts from
Skrillex evidence commit `7fece8d2693fcaa5bb33b7eeb6f72401d6803a0c`, directory
`docs/evidence/p1-stock-code-fingerprint-20261218`. The complete raw logs and
reusable original-ELF scan remain in that source packet. Provenance and copied
file identities are in [provenance.json](provenance.json).

The original-image run of source `669e8794244d4a866494cceac4586bd5105a9c0b`
ended naturally at 15:44:57 UTC on 18 December 2026, exit 3 after
1,862,758,333 instructions and 2,395.413 seconds. Its stop RIP is
`0x79336cf8b053`, opcode F3. The opted-in executable-only diagnostic reported
a complete 15-byte SHA256:
`6b142b614537986bd4f20fe9315d35d817164d36a554d806c9cfb9cd31d4b358`.
The copied [result.json](result.json) has SHA256
`5354295575d755d0e8f546737fb4fcda2c5c01bc6415edfdfc8b477dbe1f99ce`.

The scan examined 2,241 candidate executable windows at the corresponding page
offset in 45 original initrd ELF files. Exactly one window matched: original
`usr/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2`, ELF SHA256
`cd4df4f3c7b83673d61189bf2eaebd33ca4f2853ab9772b8a25e025ef99b1e81`,
file/virtual offset `0x26053`. Its first instruction is `RDSSPQ RAX`; the
inferred page-aligned load bias is `0x79336cf65000`.

The independent cross-repository check read the original full runner log,
verified its digest against both receipts and found the actual stop and
fingerprint lines. It also checked the scan counts and unique match against
the copied attribution. This pins the stopped window within the scanned
original initrd scope. It does not assert whole-rootfs uniqueness or an
independently observed process mapping.

The original and mutable disk copies both retain SHA256
`32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202`.
GPU commands and frames remain zero. No desktop or physical Switch acceptance
is claimed. Disabled-CET RDSSPD/Q compatibility is already qualified in source
`f393c246...`; its fresh full hosted and physical follow-ups need their own
observed results.
