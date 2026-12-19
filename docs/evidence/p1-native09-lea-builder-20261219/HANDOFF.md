# Native09 LEA qualification gates — 2026-12-19

S34 stopped after mounting the original root filesystem and entering systemd PID1 at the original libc instruction `67 8d 51 ff` (addr32 LEA). The corrected Skrillex source is published at `df4adc4b074d9fbe96ec29cff298e11bec175c58`, tree `c96942e46fef49eeeed87a64275fe843457df393`.

This change makes the experimental runtime builder require LEA qualification in both reference and native AArch64 modes, plus a direct native AMD64 hardware oracle. It reuses the freshly built, qualified host numeric libraries from the preceding divide gate, verifies their hashes before and after LEA execution, refuses pre-existing test output, and requires exact architecture-specific result markers. It adds four commands to the 132-command native08 build.

Builder SHA-256: `a60fc1559eab7ac4c9f4c74074bb2ba12a14a38bdb6f03400dbd4ff96cc37630`.
Test SHA-256: `0986f9940bf0e5ead8b85c183dc48dd33cea92ad93536a976b885bf418529ebf`.

The existing offline builder-contract suite passes 114 checks. The receipt explicitly distinguishes mocked build/QEMU calls from actual wrapper-argument verification. Independent review by `/root/resume_github` re-ran those 114 checks and examined the exact source hashes, marker contract, host provenance, failure propagation, and library identity. Verdict PASS, no blocking findings.

No runtime build or physical execution is claimed by this commit. Native08 remains frozen at source64c5419/builder4ba150e7; native09 must be built from this published builder commit and the exact corrected source, audited, and qualified on physical AArch64 before a new Ubuntu boot. Original Ubuntu inputs, A slot, IPL and SD are unchanged.
