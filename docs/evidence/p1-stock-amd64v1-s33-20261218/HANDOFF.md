# S33 preparation — 2026-12-18

Base Exoboot: `c4d3180de67892dda3a6351cca3d0265c00ce961`.
Root owns transfers, build execution and hardware. This lane prepares code and
bounded local controls only; no physical action or new GPU capture is added.

## Mandatory original-loader CPU initialization gate

The experimental CPU-profile builder now verifies the preserved original
loader spans and builds/runs both `x64-stock-cpu-init` and
`x64-stock-cpu-init-probe` under `qemu-aarch64 -cpu cortex-a57`. Each must exit
zero and emit the exact line `Original loader vendor/raw/active/ISA path: PASS`.
The fixture is from Skrillex local `f4b825e`, integrated by root as `51fe776`;
its make fragment owns the five probe flags and explicit numerical libraries.
The default witness is built without globally passing the probe flags.

This new gate retains the old `x64-stock-isa-gate`. The old classifier seeds
usable features, so it did not cover the original loader's unknown-vendor
branch. The new fixture executes 2,743 preserved instruction bytes from ten
spans, including vendor dispatch, raw/active feature initialization, ISA
calculation and the original property branch. Its production probe identity
must reach ISA level 1; the default profile retains its conservative identity.
This is a fault-finding profile, not release ISA qualification.

The original-loader verifier runs before experimental library compilation;
the two runtime witnesses run before general controls and packaging. Failure
or a missing marker stops the build. New commands and raw stdout/stderr are
included in the builder's existing records. No old receipt qualifies the next
CPU freeze. The exact final CPU/source bundle and runtime pins remain root-owned.

## Mandatory experimental MSR recovery gate

Before general controls or packaging, the experimental branch also builds and
runs `aarch64/x64-system-syscall` from Skrillex `a4efcf2`. Its compile receives
the same five diagnostic CPU flags and `-UNDEBUG`, and its link receives both
already-built AArch64 numerical libraries. The existing target retains its
canonical-pair flag and static link. The default initializer witness above is
unchanged. Build/run limits are 360/120 seconds.

The fixture executes MSR 0x8b clear/CPUID/read, unsupported 0x3a/0x140 and other
probes, unchanged-state faults, CPL0/CPL3 exception frames, IRET recovery and
bounded nesting. The builder requires exit zero, the exact new 84-refusal /
7-recovery success marker twice (reference and native), and the final AArch64
execution marker. Missing, old or reference-only output fails explicitly.
Fresh commands and raw results join the existing build receipts. Local builder
syntax is checked; actual execution remains mandatory in the next AArch64 build.

## Local preparation status

Builder Python syntax passes. This workspace has no AArch64 compiler or
`qemu-aarch64`; the newly mandatory execution gates must pass in the actual
next builder run. The gate commit is `8c871331d04619a79ce9334a0c924df6d14e4e2f`.
S31, S32 and the existing memory admission AWK remain byte identical.

## S33 launcher

`tools/p1/launch_stock_compressed_s33.sh` uses the new root
`/run/p0/p1-stock-amd64v1-s33-01` and `sample-33`. It keeps the original kernel,
immutable S31 base, accepted EGL/VirGL/loader chain and boot ID. The expanded
initrd is reused at `/run/p0/p1-stock-amd64v1-s32-01/initrd.img`; every launch
still checks its exact 38,792,704-byte length and SHA256
`fa8616079b7f71ac7bbe011c8a169395a29a215497d177f749bb4de404a05874`.
S32 runtime, logs and images remain in place. The original A slot is untouched.

Before prestage, launch and detached supervision, the script requires the
private S32 sample directory, the same boot ID, `raw-status=143`,
`end.utc=2026-12-18T20:53:18Z`, recorded runner PID `18197`, and absence of
`/proc/18197`. These values were supplied by root from the completed physical
attempt; this lane did not read the console. S32's status represents an owner
stop after the original glibc path was reproduced on the hosted runner, not an
automatic classification of guest success or failure. Existing all-sample PID
and active guest command checks remain in force.

The runner retains the actual existing hard limits: 8,000,000,000 retired
instructions, 1,100,000 calls, 7,200 seconds plus a 5-second kill grace. It uses
the observed touchscreen at event3 and Switch Lite Gamepad at event6, with
device-name checks. COW is new and private under S33, capped at 128 MiB including
metadata; tmpfs size and the 32,768-page mount identity check agree. Atomic
sample/supervisor-once guards, detached session/TTY/FIFO handling and the
starttime-bound memory observer are retained.

## Memory and remaining pins

No live admission is claimed. Both modes retain the existing poststage model
because the immutable base is already resident. The current MemFree reading
already accounts for retained S32 files; no old allocation is credited as free.
The guest/COW/backend reservations remain 1536/128/8 MiB, startup runtime
280 MiB, steady core 24 MiB, GPU shadows 256 MiB, and host reserve 128 MiB.
Prestage retains another 80 MiB for all simultaneously resident new transfers
and extracted files, giving a 208 MiB reserve. Reusing the initrd avoids a second
38,792,704-byte allocation. Root must measure the actual remaining files and
run fresh live admission before staging and launch.

The three runtime pins are deliberately invalid placeholders:
`__PIN_S33_RUNTIME_SHA256__`, `__PIN_S33_MANIFEST_SHA256__`, and
`__PIN_S33_SUMS_SHA256__`. `inputs_ready` rejects them. Fill the first two from
the successful future bundle receipt (`binary_sha256`, `manifest_sha256`) and
the third from the exact packaged `runtime/SHA256SUMS`. Recompute the final
launcher seal after pinning. This preparation does not substitute old runtime
hashes or fabricate a new build receipt.

## Bounded local controls

`sh -n`, `bash -n` and the read-only plan mode pass; `plan.txt` retains the full
argument list. Ten isolated predecessor controls pass, covering the exact
accepted record and rejection of wrong/missing status, wrong end time, wrong
PID, wrong boot, live PID, linked status/sample, and missing sample. The test
executes only the new record predicate with a temporary proc directory; it
does not qualify root ownership, mounts or live hardware. `local-checks.json`
records unchanged older script/gate hashes, the unpinned template hash and
the retained limits. No prestage, launch, transfer, USB, network or SD action
was executed by this lane.

## Live capacity and initrd reuse — root continuation

The live preliminary S33 check with the old80MiB transfer allowance refused:
general-free2100973568 bytes versus2264924160 required, short163950592.
The closed S32 COW has a complete verified archive plus a separately written,
fsynced and reread laptop copy. Root rechecked its SHA4135eac2...b8f7 and the
owned tmpfs mount, then normally unmounted onlythat S32 COW at command0073.
The archive02, S32 sample, runtime and reused initrd remain ontheSwitch.

S33 now accounts for the different staging workload: the37MiB expandedinitrd
is already resident and is not transferred. Before any admission, a fourth
pin must declare page-rounded runtimearchive plus every extractedregularfile,
plus4MiB for control records/working buffers, and be positive and<=32MiB.
Prestage reserves the entire32MiB bound above the unchanged128MiB hostreserve.
The fullguest1536, fullnewCOW128, backend8, startup280, steadycore24,
GPUshadows256 and allCmaFree preservation remain unchanged. The actual new
bundle must prove the transfer sum; no admission is claimed by this edit.
Poststage is still128MiB and must pass on live MemFree after actual transfers.
The new fourth placeholder is __PIN_S33_TRANSFER_ALLOCATION_BYTES__.
