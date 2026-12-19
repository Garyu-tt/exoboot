# Native06: build completed and independent artifact audit accepted

Date: 2026-12-18. The single authorized build completed with rc0 at 23:21:06Z.
Do not relaunch its driver or overwrite native05/native06 artifacts. Root owns
all Switch, USB, serial, staging and launch operations. This lane performed no
physical operation and installed no packages.

## Exact package and transfer accounting

`audit-v3.py` completed once with exit0 and empty stderr. Accepted report:
`artifact-audit.json`, 25,648 bytes, SHA256
`d6d50330738ef1524d5f0e0e5279e55698175487c2dfe755cd53bf2a8fc1ca1c`.
The local copy was fsynced and read back byte-for-byte against the laptop copy.

| Payload relative to `build-01` | Bytes | SHA256 |
|---|---:|---|
| `integrated-runtime-arm64-addon.tar.gz` | 6,874,606 | `a562a712c5224cc54b87841f3d35ceedd85c5fae0179f0a1a31dbb24248af88c` |
| `runtime/bin/linux_direct16` | 602,536 | `4c65312c115d0bdb65d4b6386d306d445dd9a66af54786e7682488037737476d` |
| `runtime/MANIFEST.json` | 225,971 | `9bd016b62b760df8e7e7a035e48e91888d6c933617f0c26070929844c80d1437` |
| `runtime/SHA256SUMS` | 2,129 | `6b5f7cff9587d20fe76fdc5e2c52cc5e79652cd899431445c146330424b1a098` |

Actual tar headers have `bin/linux_direct16`, `MANIFEST.json`, etc. directly,
with **no `runtime/` prefix**: extract into the intended runtime directory.
All 25 regular members and 4 internal symlinks match the manifest, receipt and
checksum inventory. The audit consumes the complete gzip stream for CRC and
hashes the uncompressed tar.

Page-rounded allocation:6,877,184bytes archive + 9,146,368 bytes individually
rounded delivered regular members + 4,194,304 bytes control/work allowance =
**20,217,856 bytes**. Limit 33,554,432; margin 13,336,576. The limit is asserted
before acceptance. Bundles actually inside the tar are counted as delivered
members; extra build-only inputs add zero. Root must still perform fresh
physical memory/predecessor/process admission for S34.

## Exact frozen inputs

| Input | Identity |
|---|---|
| Skrillex commit | `7ab2dba946c5c89ef3e161faefe6e0fb8d29e134` |
| Skrillex tree | `e1fb77286f669dc231e791ead0aaff059b0da1b8` |
| Published Exoboot builder commit | `668d9dead2fadbdea3a206fd9b15a5b18c15f70d` |
| Published Exoboot tree | `78221d3dd9846ef51dbfda049d25bc91a2a15d58` |
| Builder SHA256 | `6ae5f2ff0acf353bd5a5b9d9f2d447c9776997d0fae802a125645e83821077be` |
| Native-source helper SHA256 | `54185802ea7cb699ef1e7b36f3ff4956eb1fd4f201169d537011ad6afa2dea8a` |
| Native capture source archive, 13,454 bytes | `c4e33f0a47824302d2964f69342825d50c8d4ec5356a8b9d5f1c0c7ac2e97ff0` |

The source checkout is clean and the fresh bundle binds its exact commit/tree.
All 7 native files match their sealed archive and published Exoboot blobs. The
archive's own historical seal is commit 88fe317ce0ca18b24fd23c41d4ed6b6f826d2ad3,
tree de68f4ddf1d247732fe8788ccc8982fd61defae8, distinct from the later builder
commit. Published Git commit metadata independently binds the builder tree.

## Scope of accepted checks

All 97 command statuses and 194 stdout/stderr hashes are verified, including
specified negative controls returning 2/3. Actual compiler lines contain the
five experimental macros TRACK_OS_XMM, X87_SOFTFLOAT, SSE_SOFTFLOAT,
SSE_UNMASKED and PROBE_AMD64_V1, plus both freshly built numerical libraries.
The exact macro names retain their `SKR_DIAGNOSTIC_` prefix in the receipt.

Fresh gates cover PF continuation in reference/native mode, SSE address
faults, TSC clock, replay clock/HLT, captured fault records and bounded code
fingerprints. The linked runtime also passes native clock CLI checks and four
real final store-fault cases: normal64/profile16-1536 layouts, diagnostics
off/on. Actual argv binds native mode, host seed and the claimed RAM layouts.
Original-loader default/probe, MSR, reciprocal, prefix/cache and all other
mandatory builder gates remain checked. No failed gate was bypassed.

The explicit two-way cache retains 128 slots, 64KiB each and its 8MiB arena.
`SKR_DIAGNOSTIC_FIXED_CACHE` is absent from commands and compiler words.
Capture configuration is cleared during build/qualification; the runtime
defaults remain capture off and deterministic retirement clock. Release CPU
qualification remains false. No whole-guest/KDE/input/performance acceptance
is claimed by this package audit.

WSL DrvFS reports clock wrappers as 0777 despite builder chmod 0700. The audit
records that actual host projection and verifies regular/non-symlink/executable
files and exact argv. It makes no POSIX-private wrapper-permission claim.

## Standalone PF binary and separate physical evidence

`build-01/make/aarch64/x64-pf-continuation`: 992,336 bytes, SHA256
`18fa595cb78b014183ad7f7c635a12f7f2ef60bd5a9b541a9aa8172b65ce0a35`.
ELF64 LE ET_EXEC, machine 183/AArch64, no PT_INTERP or PT_DYNAMIC. Its exact
reference/native recovery-and-precise-retry-guards markers each occur once.
The final audit rechecks its unchanged hash and full-profile compilation.

Root separately reported physical PASS at 23:23:19Z: both markers once, raw0,
empty stderr, nice19. Root's 26-file archive is 445,026 bytes, SHA256
`771d803a4230fc45fdc9417808f095d94c0a9061c29297784048e0acc6edefa1`,
fsynced/read back with source hashes verified. Root receipt is
`docs/p1-native06-physical-control/physical-evidence-01.json`, commit 7913a93.
This observation belongs to that separate evidence. The package report still
correctly declares `physical_execution=false` and is not a full Linux boot.

## Single process lifecycle and audit provenance

Driver PID 24767 / PPID 24761 started 23:12:19Z; builder PID 24861 entered runtime
build 23:13:34Z. A technical interruption invalidated the old tool-cell ID.
Read-only recovery 23:16:09 verified those same owned processes; no replacement
was launched. At 23:21:06Z the driver completed rc0; both PIDs were absent.

Driver SHA256:
`80b1c8ba6823905e6da9e2974fe20cb2826bc693baa6211c7d6378b905ed84fb`.
Launcher SHA256:
`1c58733c16744200cc802d319d6662e1cbe16d049b147eb99c6854642fa4a615`.
The driver clears inherited capture configuration and PYTHONOPTIMIZE.

Accepted auditor SHA256:
`e6df182281c8020cd8cd88ba279afe6d960d06d5af10486045ad838e228fff20`.
Independent SSE-lane review found three preparation defects, all fixed before
execution: malformed status assertion, exact observer-macro check and
final-fault argv binding. The previous candidates remain preserved as
`audit-v1-unexecuted.py` and `audit-v2-unexecuted.py`; neither was executed.
No builder/runtime/source changed during these auditor corrections.

## Recovery paths

Laptop WSL base:

```
/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0/p1-runtime-probe-bbd0941-06
```

Full source bundle and all logs remain there. Important records:
`verified-inputs.json`, `published-builder-commit.json`,
`native-published-comparison.json`, `started.json`, `status.json`,
`driver-console.log`, `build-01/commands.json`,
`build-01/bundle-receipt.json`, `artifact-audit.json`, `audit-v3.py`,
`audit-v3.stdout`, `audit-v3.stderr`, `audit-v3.exit`.

Local exact report/auditor/driver/launcher and both handoffs:

```
/workspace/scratch/bbd0941aa1fa/runtime-build-06
```

Repository evidence is under `docs/evidence/p1-native06-build-20261218` in
the isolated Exoboot builder lane. Root and the S34 lane received all ready
pins before final handoff formatting. No deployment belongs to this lane.
