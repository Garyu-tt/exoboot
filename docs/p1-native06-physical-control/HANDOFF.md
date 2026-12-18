# Native06 physical PF control: PASS on Switch

The pinned binary ran on the physical Switch at2026-12-18T23:23:19Z through
root USB0101. Both exact reference/native continuation markers occurred once,
raw0, empty stderr, verified nice19. Record:
`/run/p0/p1-native06-cpu-control-01/run-attempt-28379`.
The before/after S33 closed identity was unchanged. This qualifies the small
PF control; it does not qualify a complete Linux boot, graphics or KDE.

Full26-file export was downloaded, file-fsynced, reread and all member source
hashes verified on the laptop. Archive445026B,
SHA771d803a4230fc45fdc9417808f095d94c0a9061c29297784048e0acc6edefa1;
uncompressed regular payload1009988B. See `physical-evidence-01.json` and the
retained archive verifier. No directory/power-loss durability claim is made.
The full integrated native06 runtime remains subject to its independent audit.

## Original preparation and source binding

This is an offline preparation from Exoboot `668059b`. The new launcher is
`tools/p1/native06_pf_control.sh`; its dedicated target directory is
`/run/p0/p1-native06-cpu-control-01`. Only `plan` and `run` modes exist. It has
no offload, guest-launch, capture, network, USB, deletion or package-install code.

The original native05 CPU control02 is unchanged. Root's retained result says
that control passed on Switch at `2026-12-18T22:56:04Z`; it qualifies the earlier
reciprocal fixture, not this new page-fault fixture.

## Paired source and build identity

Root's authorized native06 build supplies these fixed identities:

| Input | Exact identity |
| --- | --- |
| Skrillex commit | `7ab2dba946c5c89ef3e161faefe6e0fb8d29e134` |
| Skrillex tree | `e1fb77286f669dc231e791ead0aaff059b0da1b8` |
| Exoboot builder commit | `668d9dead2fadbdea3a206fd9b15a5b18c15f70d` |
| Builder SHA256 | `6ae5f2ff0acf353bd5a5b9d9f2d447c9776997d0fae802a125645e83821077be` |

The actual output is `build-01/make/aarch64/x64-pf-continuation` under the
single laptop `p0/p1-runtime-probe-bbd0941-06` build. The first reviewed commit
kept explicit `REQUIRED_NATIVE06_*` placeholders and rejected `run` before
host checks, records, renice or execution. The following pin-only change uses
the completed gate artifact reported by the build owner:

- CPU_BYTES: `992336`.
- CPU_SHA: `18fa595cb78b014183ad7f7c635a12f7f2ef60bd5a9b541a9aa8172b65ce0a35`.

The artifact is ELF64 little-endian AArch64 ET_EXEC, with no PT_INTERP or
PT_DYNAMIC. The actual build and QEMU run both exited0, and stdout contains
only the two required backend PASS lines. The build owner verified all five
flags, `-UNDEBUG` and both fresh numerical libraries in its compile command.
`native06-pf-artifact.json` preserves these observations, exact source/build
identities and retained evidence paths. This lane did not execute that binary
or independently reproduce the build. The separate full-package audit is
still pending at this checkpoint and will re-seal the unchanged PF artifact.

The binary must come from the fresh assertion-enabled static AArch64 target
with TRACK_OS_XMM, X87_SOFTFLOAT, SSE_SOFTFLOAT, SSE_UNMASKED and PROBE_AMD64_V1,
linked to both fresh numerical archives. Sealing must cross-check its size,
SHA256, static ELF identity and actual five-flag compiler command against the
new build receipt. The script's recorded source/flag strings are the intended
contract; the exact pinned binary hash binds the selected artifact. These
strings alone do not inspect or prove how an arbitrary binary was compiled.

## Admission, resource limits and result

The launcher requires the original S33 sample/runtime identity: boot
`6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`, PID20200/start8209942, sealed native04
runtime, raw3 and end `2026-12-18T22:41:42Z`. PID20200 must be absent, and the
shared process scan must find no known guest runtime. Host/closed-S33 identity
and guest quiescence are checked again immediately before and after the run.

The private target directory must be root-owned0700, canonical and on tmpfs
or ramfs; the host must be AArch64 with 4096-byte pages. CPU staging must use
a distinct regular executable copy, not a symlink or hardlink. Atomic
`run-once` creation prevents reuse. A refusal or completed attempt leaves its
records in place and does not reset the once-only guard.

The actual memory sample must have zero swap and
`MemFree - CmaFree >= (128 + 40) MiB`. No active-guest, RssAnon, cached-file,
COW or freed-runtime credit is granted. The CPU file is capped at4MiB, so the
40MiB envelope consists of32MiB process address space, at most4MiB staged
binary and4MiB supervisor/record allowance. This is an enforced conservative
plan, not a measured physical RSS claim.

Invoke the file as a dedicated `/p0/busybox sh` process, never source it.
The still-running owner renices itself to19, verifies its own unchanged
starttime and nice field, then forks the child. The child inherits that
priority; no unavailable `nice` applet is used. Limits stay AS32MiB, stack1MiB,
CPU30s, wall60s plus2s kill grace and zero core. The selected capture and loader
environment variables are cleared before execution.

Success requires raw status0, empty stderr and exactly one of each complete
line:

```text
Page-fault continuation reference: recovery and precise retry guards PASS
Page-fault continuation native: recovery and precise retry guards PASS
```

The launcher also rechecks the CPU seal after execution. It reports
`NATIVE06_PF_CONTROL_PASS` with `kde_claimed=false`; this unit cannot establish
a Linux boot, the exact earlier S33 context, KDE acceptance or GPU performance.

## Offline validation and independent review

All39 focused controls in `tests/native06_pf_control_plan.py` pass. They cover
argument/mode handling, an actual unsealed-script refusal, positive/invalid
size and digest pins, the exact memory threshold, no-RSS credit, malformed
memory samples, exact/mismatched S33 records, existing PID refusal, changed
runtime bytes, both backend markers, duplicates, substring-only output,
nonzero status and stderr. Synthetic state fixtures stub ownership checks;
real target mounts/process state, timeout behavior and CPU execution are not
claimed by these tests. Shell syntax and whitespace checks also pass.

The independent read-only reviewer found no blocker in guards, once-only
behavior, environment or caps. It confirmed all five shared host/process/
memory/snapshot/self-renice functions are byte-identical to native05 at668059b.
Reviewed script SHA256:
`0d270bc2d797834432c688441c3f7c7f7fe00557d73d6d44b0cadda08e00d438`.
`offline-controls.json` records script/test hashes and every case.

After pinning, all39 offline controls pass again, including refusal of a copy
with explicitly unresolved pins. Current script SHA256:
`80a8bc0a5b9f32c58ff6dd8cef923719436c10b1b12b2bedc80f7f738ac91698`.
Only the introductory comment and two artifact assignments changed after the
full source review; admission, priority, limits and result checks are intact.

No binary placeholder remains. Actual target admission, staging and execution
belong to root; this record does not claim that those steps occurred. No
additional compilation, target transfer, Switch, USB or physical execution
has been performed by this lane. Root retains exclusive control of target
paths and process scheduling. The cache observer is not included or enabled.
