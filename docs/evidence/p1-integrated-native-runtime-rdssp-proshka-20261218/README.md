# Integrated ARM64 runtime: compressed stock disk and disabled-CET RDSSP

Frozen source `f393c2468a791dbaf3c8d740eebcc2539623e246`, tree
`a3a37993b2203f63f440b75341591e6fed73adf5`, was built in a separate
WSL staging directory on 18 December 2026. Published Skrillex commit
`6dba7266aadb782a97ff2f71030f100a8fd7b156` has the same source tree.
Previous v2 artifacts and donor checkouts remain unchanged.

## Identities and qualification

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| Complete ARM64 addon | 4,423,652 | `c920d716bbc41fbc16ab30a0f3e76a622e5919f0458fe07ab533475d504b70ae` |
| Native executable | 523,488 | `1c4a1519a73cda93bf999d1f8debde4b51918b46579f44e81492257423a1a3f9` |
| Runtime manifest | See exact file | `e57614660f7a26f4e74c00a8002a6e10abd5d6c2bac56724497bdf401a48d6cb` |
| SHA256SUMS | See exact file | `2b12886c17a0ae35f8c4a2a2c5d2d78969b4f313deaaed72d7b6fd4d55a40344` |
| Complete qualification packet | 457,740 | `704cea3ad2b38bac09a100a4e18e990f543482e62da570fe975b98ecd7ab633e` |

The build completed with exit 0 in 202.829 seconds. The manifest contains
69 commands, including their argv, observed return codes and stdout/stderr
hashes. Expected refusal and guest-HLT returns are not relabeled as exit 0.
The export preserves 156 exact text records; the coordinator independently
verified every record's size and digest and all 69 command output pairs.

The recipe qualifies CPU semantics (including disabled-CET RDSSP), direct
native-cache prefix validation, opt-in executable fingerprints, VirtIO
devices, host RNG redaction, compressed disk/COW controls and original stock
disk reconstruction. Exact invocations and all component results are in
[MANIFEST.json](MANIFEST.json) and [qualification.json](qualification.json).
The default direct-cache geometry is retained.

## Scope and physical follow-up

This packet qualifies the cross-build and component controls. Its
`physical_execution: false` fields remain unchanged. The coordinator later
delivered this exact addon to the Switch and verified the extracted checksum
list; that observation is recorded separately in the
[S31 physical packet](../p1-stock-compressed-s31-20261218/README.md).

The native GPU smoke test must distinguish NVIDIA host diagnostics from
guest UART bytes and cleanup clear frames from guest rendering. A host
clear frame with zero guest GPU commands does not establish a rendered
guest desktop. S31, KDE and accelerated guest rendering require their own
observed results.

The original Ubuntu kernel, initrd and disk contents are unchanged. The new
instruction semantics and compressed storage implementation reside in the
translation and host layers.
