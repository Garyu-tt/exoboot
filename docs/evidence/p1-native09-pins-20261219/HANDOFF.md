# Native09 audited pins for CPU controls and S35

The 20 dispatcher constants and seven S35 constants are now filled from the
completed native09 artifact audit. Only those constants changed in executable
scripts; S34 closure predicates, memory admission, execution logic and original
Ubuntu inputs remain unchanged. This supersedes the unresolved-pin status in
the earlier native09 preparation handoffs.

## Provenance

- Source: `df4adc4b074d9fbe96ec29cff298e11bec175c58`, tree
  `c96942e46fef49eeeed87a64275fe843457df393`.
- Builder: `e9e456beee1d167c19909f8da9726dae9f64bbc1`, file SHA256
  `a60fc1559eab7ac4c9f4c74074bb2ba12a14a38bdb6f03400dbd4ff96cc37630`.
- Exact audit SHA256:
  `fcaa70312e55b69e3c57b71c7fea55cc59b32193f5908fcb48a59d8d59b3810c`.
- The sole build finished naturally at `2026-12-19T13:11:58Z`, status zero.
  Audit exit zero and empty stderr were confirmed. The locally verified export
  contains 136 command records and 272 matching stdout/stderr hashes, including
  the 31 intentionally nonzero refusal controls.

`native09-artifact-audit.json` is the exact audited record; `pin-receipt.json`
maps every changed constant to its field. Manifest and SHA256SUMS bytes were
rehashed against the audit, source fields match the manifest's actual exact-line
format, and the bundle receipt agrees with the package hash and size.

## Artifacts and allocation

The runtime is 602,544 bytes, SHA256
`fb8a4596ec982a44f02a414ac8a626ac1b82ce351cbeb80284e4d49d4681306b`.
The retained package is 7,488,079 bytes, SHA256
`278c65edcb655ac17908334469bb48de0625dbfa62116edc37cc10dce8516093`.
The page-rounded package (7,491,584), extracted regular files (9,850,880) and
unchanged 4 MiB work allowance total **21,536,768 bytes**, below the unchanged
32 MiB transfer allowance. The eight static AArch64 control binaries retain
the exact full-profile compilation and output provenance in the audit.

## Post-pin verification and remaining physical work

- Existing native09 dispatcher suite: **130/130 PASS**, empty stderr.
- Existing S35 suite: **82/82 PASS**, empty stderr. Three whole-script checks
  that apply only to an unresolved production packet are skipped after pinning;
  the synthetic unresolved-field refusal checks still run.
- `git diff --check`: PASS.

These checks execute local shell predicates and synthetic fixtures only.
No device access, staging, CPU qualification or S35 launch occurred in this
pinning step. Root must run and retain all eight physical native09 control
results before launching S35, then perform fresh host/closed-S34 identity and
memory admission through the unchanged guards. The launcher does not itself
look up a physical-control receipt. A slot, common IPL and source Ubuntu are
outside this change.
