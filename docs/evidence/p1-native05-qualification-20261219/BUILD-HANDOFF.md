# Frozen laptop ARM64 runtime native05 — complete and independently audited

Owner: `/root/repo_state`. This lane performed no Switch, serial, USB, live guest,
whole-guest VM launch or deployment action. Existing native03/native04 and active physical S33 were
preserved. The new native05 package is a future candidate only.

## Frozen identity

- Skrillex: `c6e936090dc7676cd1d82a3ee2c4057ddb241b93`
- Skrillex tree: `b2d7cef0308d80d9006dae30a287694100a0ca99`
- Published Exoboot builder: `11bfdc4c00cf0dfe6466fefc094f02a6a34f1682`
- Published Exoboot tree: `0280943ac25c0412a44415a74cdf348e132d21ee`
- Builder SHA256: `b66186950c0fa22eb79c13d9b1d181fa8c6f56ada8a6819e1e0249ca73dc71c7`
- Adjacent helper SHA256: `54185802ea7cb699ef1e7b36f3ff4956eb1fd4f201169d537011ad6afa2dea8a`
- Explicit native source archive path:
  `docs/evidence/p1-native-capture-integration-20261218/native-source.tgz`
- Native archive: 13,454 bytes, SHA256
  `c4e33f0a47824302d2964f69342825d50c8d4ec5356a8b9d5f1c0c7ac2e97ff0`
- Native export source: `88fe317ce0ca18b24fd23c41d4ed6b6f826d2ad3`,
  tree `de68f4ddf1d247732fe8788ccc8982fd61defae8`

All seven native archive files were compared byte-for-byte and by Git blob hash
with the corresponding raw files at published Exoboot 11bfd. These are distinct
identities: the receipt's exoboot_commit/tree name the sealed native export,
while the builder revision is separately pinned above. A fresh shallow source
bundle contains the exact Skrillex commit. Final checkout and working tree were
verified unchanged.

## Location and process lifecycle

Laptop WSL root:
`/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0/p1-runtime-probe-bbd0941-05`

Windows root:
`C:\Users\mIrbI\Documents\Exoboot-Skrillex-Continuation\cab492c50379\p0\p1-runtime-probe-bbd0941-05`

Archive relative to that root:
`build-01/integrated-runtime-arm64-addon.tar.gz`

The sole launch began `2026-12-18T21:56:14Z`, driver PID 18633 / PPID 18630.
Builder PID 18729 entered runtime-build at 21:57:55Z and finished at 22:06:03Z.
Driver completion was `2026-12-18T22:06:08Z`, rc0. Both owned PIDs are now absent.
No running functions cell or detached duplicate remains.

The synchronous MCP call g3:26 timed out at transport level. Read-only inspection
confirmed the same driver and builder alive; no retry occurred. The compressed
driver was staged in commands no longer than 1000 characters and its decoded
SHA256 verified before the sole launch. `started.json`, `status.json`,
`driver-console.log`, phase logs and build-01/commands.json remain on the laptop.

## Qualification

Profile: `experimental-amd64-v1`; native cache: `two-way`, preserving 128 slots,
64KiB per slot and 8 MiB arena. Release qualification remains false. Existing
cross-compilers and pinned dependencies only; no installation or service change.
The driver removed EXO_NATIVE_CAPTURE_DIR from the build/control environment.
Capture is therefore off for normal controls and packaging.

All 80 recorded commands met their expected status and all 160 stdout/stderr
hashes match retained logs. Expected negative CLI statuses 2/3 are preserved;
this is not a claim that all commands return zero. Verified mandatory gates:

- Original stock-loader fixture and default/probe initializer paths: PASS.
- Full-profile MSR reference and generated AArch64 execution: two exact 84 atomic
  refusal /7 CPL0/CPL3 frame-IRET recovery markers plus final AArch64 marker.
- RCP/RSQRT exact reference/native marker:
  `Legacy RCP/RSQRT: hardware=0 API=59160 guest=23664 faults=72 PASS`.
- Two-way fixed-cache prefix/A-bit-alias gate: PASS.
- Fresh ARM64 CPU/MMIO/input/GPU/ELF/RNG/stats/fingerprint/block/net controls,
  integrated binary build, loader resolution and synthetic CLI/package controls.

The MSR/RCP gates used all five intended CPU flags and both numerical libraries;
the original-loader build retained target-owned default/probe flags. The final
runtime carried those CPU flags plus the two-way cache flag. Native presenter
and replay-native-output compiled for ARM64 from the newly verified capture
archive. This does not qualify a physical capture, NVIDIA operation, real KDE,
input usability, guest boot or performance.

## Independently verified artifacts

| Artifact | Bytes | SHA256 |
| --- | ---: | --- |
| Runtime archive | 6782811 | `af40494b016a53263ca8bc76d1a9739879b12ad0ab5ffc854e31a7ad17513e3c` |
| runtime/bin/linux_direct16 | 602072 | `801b089f31d9577c189ceae8c89c4b3fc68ddc50445df8d5ec942f4ac7c490b7` |
| runtime/MANIFEST.json | 170734 | `66997d560f4a40c6052648622ace94f1f5f516b80854cc6c77c928e71e943cf8` |
| runtime/SHA256SUMS | 2129 | `7f459f1a521a214f1d24484078cecc198998f816315cdc10ce13ff851d0352b7` |
| Source bundle | 5552354 | `fc7d85c5ea8c4004b94498206ce7ce8eb16a67df3db454bada403f764381e12d` |

The archive has 25 regular files and 4 symlinks. Every regular tar member matches
its built runtime file, every link target matches, SHA256SUMS has the exact
regular-file inventory, and the manifest inventory and command receipts agree.
Raw archive members are `bin/linux_direct16`, `MANIFEST.json`, etc.; there is no
`runtime/` prefix. A future launcher must extract into its runtime directory.

Regular payload bytes:8,934,501. Archive plus unrounded regular bytes:15,717,312.
Requested transfer allocation with 4096-byte pages:

- Rounded archive:6,782,976 bytes.
- Sum of independently rounded actual regular tar members:8,990,720 bytes.
- Control/work allowance:4,194,304 bytes.
- Total:19,968,000 bytes <=33,554,432; margin13,586,432 bytes.

Actual embedded source.bundle/native-source.tgz members are counted once.
Separate build-only input copies are excluded. Per-file allocations and exact
raw member names are retained in artifact-audit.json. This transfer allowance
does not cover a new guest/COW residency plan or an enabled capture buffer/file;
those require a separate future target admission. No deployment occurred.

## Audit provenance and recovery detail

Driver:7,426 bytes, SHA256
`3c1249abba08350895d1eeb577f0f7b4cf27eef7759253eea4d543e98e6f765b`.
Final auditor audit-v3.py:10,726 bytes, SHA256
`abbe8a41592bd5fc00a7fe2b0094d16d344301f8573163d7ec0d59204d457718`.
Final artifact-audit.json SHA256:
`beb21d5c6ba49ed52318fefb3811d9c4a0de925bd9df7d5f8f3c14dc3441639a`.

SSE agent independently reviewed audit additions. Its observation prompted an
explicit 32 MiB assertion in audit-v2 before execution. That attempt then exposed
an auditor-only predicate error: substring CPPFLAGS= also matched ordinary
VIRGL_CPPFLAGS=. audit-v3 narrows the check to exact variable prefixes, preserves
the allocation assertion and passed all checks. Prior audit.py/audit-v2.py are
retained. No frozen builder, source or package was edited to pass the audit.
Final audit-v3.stdout/stderr are on laptop; stderr is empty. Full command logs,
receipts, source comparison and bundle remain there. The local scratch directory
holds the driver/auditors, this handoff and a byte-identical compact audit copy.
