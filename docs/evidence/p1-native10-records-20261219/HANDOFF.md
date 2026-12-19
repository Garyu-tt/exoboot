# native10 checkpoint — full build complete, physical qualification pending

## Recorded outcome

The native10 build and its full build-host artifact audit completed with status **0** on 19 December 2026. The single recorded build ran from **17:47:15 to 18:14:46 Kyiv time** (2026-12-19T15:47:15Z to 2026-12-19T16:14:46Z), **27 minutes 31 seconds**. `completion/started.json`, `completion/status.json`, both exit files and `completion/audit-01.log` preserve the original records.

The completed command contract contains **147 commands / 294 raw stdout and stderr streams / 37 intentional nonzero statuses**. The nonzero results are the explicitly expected refusal/CLI/fixture outcomes. The contract retains 135 of native09's 136 commands, replaces the old zero-status runtime-stats CLI gate, and adds 12 fixed-cache diagnostic commands. This checkpoint contains no new test execution.

The recorded build owner is WSL PID **62791**, start ticks **8873651**, boot ID **099d7ab4-fe97-48db-b7f3-46d2128d2af7**. Root separately reported fresh owner absence at 16:24:19 UTC. That observation is not independently repeated here; the earlier read-only monitor receipt explicitly has `live_owner_absence_independently_checked=false`.

## What is included

`native10-qualification-records-v1.tar.gz` is the exact verified **343,969-byte** record export:

```text
SHA256 4de2a0ff9a4c10f4c234af38f48c9a60b20036a9b61062664d21458b4df3122e
```

It contains **346 regular members**, totalling 2,292,186 uncompressed bytes, including the full build-host audit, manifests/provenance, original command records and all 294 raw streams. Runtime/control ELF files and the integrated runtime package are **not included**. A source-only archive and build/verifier scripts inside the record export are provenance material, not runtime binaries.

The adjacent export receipt retains every member's size/hash. `transfer-manifest.json` preserves the original chunk/receipt transfer seals without duplicating the transfer chunks. `root-verification.json` is the unchanged root recheck result. `independent-export-review.json` is the already completed independent **PASS_TRANSFERRED_RECORDS_AND_RAW_DIAGNOSTICS** review, with **1,547 recorded checks**, gzip/footer and all member/stream hashes checked. Its preceding record review is included because the final report binds that receipt by SHA.

The full build-host audit is archive member `artifact-audit-native10-v1.json`, **165,474 bytes**, SHA256:

```text
19ef98c2619b47b78bbd85b4af2c3c9128700858032f38d50ed27233815240eb
```

This preparation only copies and checks the identity of existing evidence. It does not rerun those verifiers or claim a new full binary audit in this workspace.

## Canonical source and builder

| Component | Commit | Tree |
|---|---|---|
| Skrillex | `212fe0ea3f0a2e3991fc3c0904e645c66b532a04` | `86d03b53ab6cf079ba357efd4c002509438736df` |
| Exoboot builder origin | `c7ca0feda86b6cb86e9f4724618ed055da66d092` | `a2e5d4ddf9deccbfec2d4370161f326cb6cc1abe` |

The builder origin is bound by **11 file blobs and six raw Git tree objects**. `build-artifacts.json` preserves that proof identity and the distinct raw bundle-receipt build-checkout metadata (`88fe317c…` / `de68f4dd…`); the canonical origin is not inferred by treating those local checkout fields as the public commit.

The frozen pins file SHA is `c526b05b9f29dfe733d73ce1f093e6b5c7352e75a55d5c7357d98cd7ba57d51a`. The full auditor SHA is `edd7554567d5e00362c0d555351b30d9f773eea4de44fd34988cc758c4774864`. Native09 preservation is recorded in the full audit and carried into the compact artifact summary.

## Artifact hashes

The following seals come from the completed **build-host full artifact audit**. The runtime, package, source bundle and three diagnostic ELF bytes remain at the build location. The manifest/checksum metadata is available inside the record export.

| Artifact | Bytes | SHA256 |
|---|---:|---|
| linux_direct16 | 602,544 | `cd32e97080de35df18d316bea0800e2728193ddac596a7fdf4a6c557a1eadce0` |
| integrated-runtime-arm64-addon.tar.gz | 7,582,615 | `2b36d04ef397eedebb3bcee8a2a2488eb69d4d33b874fae6c6214275411fb8d1` |
| MANIFEST.json | 397,470 | `bccea18e514aee0e2d14c66effd78c54b07e531e5b52f380e032f399288f698c` |
| SHA256SUMS | 2,323 | `73c9306edc8bc880bfefb6356bf8387a525ab0339a9a376227ee804092cc62ad` |
| source.bundle | 6,308,549 | `00849bf7e20ea8ec2fd4d897a9cc1998a2047c9f5069b913a45bd24d3433a218` |
| diagnostic numeric | 705,584 | `c058016e17888d790d552c59bc7d53e082f36f7dbd99d2955846bef6501e856b` |
| diagnostic off | 927,704 | `a61557f03a8c29de1bfb7b23f4fe6ebae6d09b3935af01ac490682481b599af9` |
| diagnostic on | 927,888 | `9a055552b7c3a1abda51b09a3fc07df3aaefdec56a2d2d748509ea245bc5f4bc` |

All exact build-host paths, ELF metadata, diagnostic stream seals and the full audit's transfer-allocation result are in `build-artifacts.json`. The recorded runtime/package transfer allocation is **21,823,488 bytes**; it is an accounting result, not a fresh physical memory admission.

## What the diagnostic records establish

The v2 fixed-cache diagnostics expose **28 counter fields**. The archived expanded compiler command establishes the diagnostic ABI flag for `source/x64_run.c`, `tools/linux/replay_system.c` and `tools/linux/replay.c`. The raw records cover numeric units, aggregation/saturation, generated AArch64 off/on parity, exact-fit and overflow boundaries, refusal/regeneration behavior and v2 CLI controls under the recorded host/QEMU execution environment.

The off/on controls have identical **3,268-byte stdout** and identical, **nonempty 29-byte stderr**. Their stream SHA256 values are respectively `7688f99f0975d627047e6f28f4a3040cb46550e515839c495ee0e76dc9098516` and `b7a069ddd864752ca0c122df68ecadf1c6b94b8a77e4d67888b588b698b9dca6`. The numeric control has 93-byte stdout and empty stderr. These are preserved raw results, not placeholders for future physical execution.

## Remaining boundary

At this checkpoint **native10 has not been executed on the physical Switch**. Its record-export PASS does not qualify a whole Linux boot, first guest pixel, KDE, guest acceleration or a speed improvement. The build-host runtime/package/library/control-byte audit is hash-bound evidence; those bytes were not downloaded in this record export, so a local full binary re-audit is not claimed.

Before any physical use, root still needs actual ELF/package transfer with exact byte rehash, then the separately prepared three-control physical qualification and raw-result review. An active guest must be closed and preserved under its existing rules first. G01 and its native09 runtime are outside this checkpoint and were not changed by preparing it.

## Publication and integrity

This is a **publication preparation directory**, not a Git commit. No root worktree, GitHub issue or PR was changed. Root owns review and publication. `checkpoint.json` maps the copied files to their original evidence paths and records copy/readback identity. `SHA256SUMS` seals every other checkpoint file, including this handoff and both review reports.
