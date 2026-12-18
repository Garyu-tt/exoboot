# Presenter v4 native-source export and full ARM64 qualification

This packet qualifies a new explicit source pin and complete runtime rebuild
for the resource/cursor/clear counters. No Switch, physical GPU, COM, USB or
network configuration operation was performed. S31 and the v2/v3 packages
remain separate, preserved configurations.

## Source identity

The seven native input files in `native-source.tgz` are read from immutable
local Exoboot `e7a5e13b837786bcb0367b7455aad346ea7a8446`, exact tree
`40b63e449af5b82355b9acc52681a5f860f4c268`, which matches published feature
commit `93695e19edc126153e336f0511d88a1563de6696`'s tree. The archive is
9,921 bytes, SHA256
`3f1f7c7be93e6b8184e54e07655869568c89de43a0a239cb29a64b5749243a97`.
`native-source-export.json` records every file's Git path/blob, length and
SHA256. `independent-export-review.json` records a separate comparison of
all seven archive payloads with the frozen Git tree.

`legacy-native-source.tgz` preserves the old default archive without changing
its provenance: 9,406 bytes, SHA256
`670a78a4eb07ffb3c861e49c3364bff4a3752eeaa5f5c99e0f426efdabed9b19`.
It is a compatibility-control input, never a payload source for the new export.
The 34 author controls and four parser-refusal stdout/stderr pairs are under
`archive-controls/`; the portable runner is `tests/native_source_archive.py`.

## Full rebuild

Skrillex remains exact `f393c2468a791dbaf3c8d740eebcc2539623e246`, tree
`a3a37993b2203f63f440b75341591e6fed73adf5`. The build used all original
compiler and dependency seals, direct fixed-cache geometry, and the new
explicit native-source archive. Every native runtime consumer was rebuilt against
the appended presenter fields. Its bounded driver completed all 69 command
gates with exit 0 in 186.494486564 seconds; no whole guest boot was performed.

The durable laptop output is:

```text
C:\Users\mIrbI\Documents\Exoboot-Skrillex-Continuation\cab492c50379\p0\p1-integrated-runtime-proshka-20261218-v4\build-v1
```

| Artifact | Bytes | SHA256 |
| --- | ---: | --- |
| `integrated-runtime-arm64-addon.tar.gz` | 4,426,173 | `669e55ad6aa478813fd8f5a193d55989389d4e302444750b97d144f5096cdb46` |
| `runtime/bin/linux_direct16` | 523,488 | `c8ecd6e95fe585739d89d53c323d72c1d34e430887064899f9a119706c5d29af` |
| `runtime/MANIFEST.json` | 146,390 | `95b79cef071417999beb2225bd1c8ee62ca75b1d2ca24f9128e54b2347d4381c` |
| `runtime/SHA256SUMS` | 2,129 | `8867357830c63e31d62799990731a84260a1312076e79fb7d7030e90c92872ee` |
| `runtime-build/qualification.json` | 513,844 | `c3c5ffa235b8ddb7e19bc9b1b38f31e7d7c069ad477043d139aa390f2287476a` |

The qualification file contains 165 records with raw text, byte length and
SHA256. Each is also restored under `runtime-build/raw/` without newline
normalization. It contains the exact launch argv, all 69 command stdout/stderr
pairs, full compile/link/dependency inputs, native selection, manifests,
original-image byte verification and before/after v3 donor checks.
`independent-runtime-review.json` verifies all 165 raw record hashes, the 69
command output pairs, the selected native compilation and the final link. The addon
inventory has 25 regular members totaling 6,526,181 bytes and four relative
library symlinks; each archive member was compared to its runtime counterpart.

`transfer-byte-control.json` preserves a preparation-only refusal: Windows
text transfer converted the script's LF to CRLF, and the pre-execution digest
guard rejected it. The received script is retained in the raw packet. A
base64 transfer then reproduced and verified the original bytes. Production
inputs and the driver were transferred as encoded raw bytes from the start.

## Acceptance boundary

The earlier actual-presenter/Mesa controls reproduce the original opaque-black
cleanup frame with zero guest commands and verify the corrected partitions,
failure paths and sanitizer behavior. This packet adds complete ARM64 native
compilation/linking and the existing synthetic CPU/device/CLI qualification.
Physical NVIDIA validation of the new log fields is still pending. Neither
the old cleanup frame nor a resource counter alone establishes guest graphics,
KDE, optical output or hardware-accelerated guest rendering.
