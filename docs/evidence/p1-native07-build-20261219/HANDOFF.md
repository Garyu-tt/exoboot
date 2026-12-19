# Native07: frozen dense runtime built and audited

The sole laptop WSL build completed with exit 0 at **2026-12-19 00:58:38 UTC**.
The separately reviewed `audit-01.py` then completed once with exit 0 and empty
stderr. This packet records build and named control qualification. It contains
no Switch execution, whole Linux boot, KDE, graphics-acceleration or performance
acceptance. Existing native06/S34 processes and artifacts were not changed.

## Accepted artifacts

Paths in this table are relative to the remote `build-01` directory.

| Artifact | Bytes | SHA256 |
|---|---:|---|
| `integrated-runtime-arm64-addon.tar.gz` | 6,930,204 | `2c5f56626a4e72546fa68a52ef80add1c6257a48c49a4065f481f3378cc7f36f` |
| `runtime/bin/linux_direct16` | 602,472 | `ede41b244161d6a98899a4f50af86596c3e03d0306ac6cdead81f9be43ee4cf4` |
| `runtime/MANIFEST.json` | 282,128 | `22bfb00442b2c9f23e60c73e326b66405af2f45b60ee05815ad927e84acb03eb` |
| `runtime/SHA256SUMS` | 2,129 | `16d01bb3ef6c40025b6c9f2b18a955f9ca944b3e8215144ab448289639d71578` |

The tar has 25 regular files and four internal symlinks. Its member names have
**no `runtime/` prefix**. The audit checks every member against the on-disk
runtime, manifest and checksum inventory, and consumes the complete gzip stream
including its CRC footer.

Page-rounded transfer accounting is 6,930,432 bytes of archive + 9,252,864 bytes
of delivered regular files + 4,194,304 bytes of control/work allowance =
**20,377,600 bytes**. The retained limit is 33,554,432 bytes. This is package
accounting; a later physical launch still requires its own live admission.

The accepted 102,498-byte report has SHA256
`5da93847b8d9b2f3dc622e0a612e5957e6fa2558c28b50834a34f47a0eea4fa4`.
Its common repository copy is
[native07-artifact-audit.json](../../p1-native07-physical-controls/native07-artifact-audit.json).
The raw evidence archive below contains the identical report as
`artifact-audit.json`; this directory does not add another loose copy.

## Frozen inputs

| Input | Identity |
|---|---|
| Published Skrillex source | `073ebcd63f26f1c82c0cc2b7b69019a3310ed28d` |
| Source tree | `a30ee877a1260f856f3a20c6cfbe0572084a8fba` |
| Published Exoboot builder | `4b5f7e9a59209e3c45c6eeb233474ebcb5ad8462` |
| Builder tree | `9fe2db53bf6564f86347ccb4f4d735b06c74deba` |
| Builder SHA256 | `d5130abe429cf73a78d1cffeec4d0bc1c77da55e92b5da874050e5725bae996d` |
| Fresh source bundle | 5,686,378 bytes, `e5499ecd89e6585f86edc60b818df3b0b632b7e067d2fefa6c41de0c639d89a6` |
| Native source archive | 13,454 bytes, `c4e33f0a47824302d2964f69342825d50c8d4ec5356a8b9d5f1c0c7ac2e97ff0` |
| Native source helper SHA256 | `54185802ea7cb699ef1e7b36f3ff4956eb1fd4f201169d537011ad6afa2dea8a` |

The clean checkout, exact commit/tree and fresh Git bundle were verified before
the build and checked again afterward. All seven native source files were
compared byte-for-byte with their published builder-commit blobs. The archive
retains its historical seal, commit
`88fe317ce0ca18b24fd23c41d4ed6b6f826d2ad3`, tree
`de68f4ddf1d247732fe8788ccc8982fd61defae8`; that seal identifies the unchanged
native files rather than the newer builder commit. Subsequent documentation
commits on the development branches do not change these compiled inputs.

## What passed

The audit checks **123 command statuses and 246 stdout/stderr hashes**. Nonzero
CLI controls are checked against their explicit expected exits 2 or 3. Fresh
full-profile reference/AArch64 gates include PF continuation, CPL3 CLI/STI/HLT
general protection, REP MOVS page semantics, SSE address faults, TSC/replay
clocks, fault records and bounded code fingerprints. Original-loader
default/probe, MSR recovery, reciprocal, input, VirtIO, ELF, network, compressed
block and linked-runtime CLI controls remain required.

Actual compiler lines contain the five experimental definitions
`TRACK_OS_XMM`, `X87_SOFTFLOAT`, `SSE_SOFTFLOAT`, `SSE_UNMASKED` and
`PROBE_AMD64_V1`, each with its `SKR_DIAGNOSTIC_` prefix. The current compiler
reports Ubuntu GCC 15.2.0-16ubuntu1; its executable hash remains the builder's
pinned `50d0961827e521a7c06d7794d4b15282559a117d365a149aaca5726917ab1603`.
The archive has been built with the explicit `dense-two-way` profile and an
unchanged 8 MiB arena. Conservative/default profile selection is unchanged.

The dense qualification freshly compiles all 14 recorded layout fields against
the actual source header. It executes wide/dense layout and native controls,
then the existing SMC, prefix/A-bit-alias, concurrency and bounds controls in
both geometries: **12 executed controls**. Recorded dense geometry is 6,291,456
bytes of code, 65,536 bytes of uncached overflow, 1,683,456 bytes of metadata,
768 replacement bytes and 347,392 unused bytes. The metadata entry is 1,096 bytes.

The dense native control executes every one of 1,536 slots, observing 3,072
subsequent hits and 1,536 emissions/syncs. Its controlled 384-PC workload retires
49,153 instructions, executes 24,576 native blocks and records 24,192 hits with
384 emissions. A 5,448-byte overflow block executes eight times with zero hits,
16 emitter calls and eight syncs. These are bounded fixture results, not a
captured Linux trace or a measured console speedup.

The main and density controls each build fresh numerical libraries. Both
copies have the same observed hashes:

- x87, 141,484 bytes:
  `a88232293b49d520c67c84e78f583df80e2e7bbb437e61b50f169798e00bb4b1`.
- SSE, 85,230 bytes:
  `05d596ce35c22ba9f7d98feb802e6f8e11c29666e31598bd09341e8d259a4433`.

Cache observer flags are absent. Capture configuration was cleared for the
build. CPU release qualification, whole-guest boot and physical execution
remain false. The separate source qualification owns its before-change default
object comparison; the integrated builder does not claim to repeat that proof.

## Four standalone controls available for later qualification

All four are ELF64 little-endian, ET_EXEC, machine AArch64, with no PT_INTERP or
PT_DYNAMIC. Their complete stdout, zero-length stderr, load segments, exact
compiler argv and source identities are recorded under `standalone_controls`
in the common audit report. Combined page-rounded file size is 4,050,944 bytes.

| Binary | Bytes | SHA256 |
|---|---:|---|
| `make/aarch64/x64-pf-continuation` | 992,328 | `3a534787d0352e440977c3442d3d15b1d95599d35682c2cb986a0739844307c1` |
| `make/aarch64/x64-user-gp` | 992,608 | `05d423a6ffce1bf725b8e115d37499fcd533b3533f752e68ebd7650714fac023` |
| `make/aarch64/x64-movs-page` | 1,129,504 | `eb4c4d02c9a7dfaf162042d0347e075a77b1d4378a6b6cfc0f335c26b5c034cc` |
| `dense-cache-controls/make/aarch64/cache-density-dense` | 926,224 | `923d37f02f1c77e6dcc2038b771d4d98aa140c82f5a71d8bd3b7271660f81045` |

No control in this table was run on the physical Switch by this build lane.
Root owns any later physical control/staging decision and preserves live S34.

## Lifecycle, review and retained records

The driver launched once at 00:44:24 UTC as PID 30204/start ticks 3456555 on WSL
boot `099d7ab4-fe97-48db-b7f3-46d2128d2af7`. It entered runtime-build at
00:45:37 and completed at 00:58:38, using nice 19 and two Make jobs. No packages
were installed. Initial overlong transport requests failed before creating
the target directory; absence was checked before chunked, hashed staging and
the sole launch.

The independently reviewed auditor has SHA256
`1ab7d8ed9499867ba2dcadc7282fdf246bde7e48149cba0886e708d106879fbb`.
Review fixed a reporting-key collision before execution so all four density
compiler records remain distinct; all gate assertions were retained. No failed
build gate or executed auditor was bypassed. WSL DrvFS projects wrapper modes
as 0777; the report retains the observation and validates regular executable
files and exact argv, without claiming POSIX-private permissions.

`qualification-records-01.tar.gz` is 145,410 bytes, SHA256
`a3ebcbb2bb88742564ba50de4d392709a8380083e0ea464c0f89825f5e2b6dce`.
Its 285 regular members include all command logs, manifests, input comparison,
ownership records, scripts and the accepted audit. It intentionally omits
runtime/control binaries and the full delivered package; those remain at the
remote base. The archive was downloaded in verified chunks, fsynced, read back
and checked against its complete hash before safe local extraction.

Remote base:

```
/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0/p1-runtime-probe-643a-07
```

Local complete report, records and scripts:

```
/workspace/scratch/643a1bdca0ea/runtime-build-07
```

Do not rerun the completed driver or overwrite its output directory. Any new
source/build qualification needs a new owned directory and its own pins.
