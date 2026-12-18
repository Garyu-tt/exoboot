# Continuity for the B130 integration

Updated: 2026-12-18 (Europe/Kyiv).

This file records the owner's current constraints for the B130 continuation.
Start with [docs/B130-TAKEOVER-20261217.md](docs/B130-TAKEOVER-20261217.md) and
its linked receipts. Historical chats, R228 documents, review logs and old
handoff plans are evidence of earlier work; they do not override these current
instructions. The new P0 direction below supersedes the earlier source-only
scope; it does not convert an old build or diagnostic into physical evidence.

## Current P0 direction

**Latest physical checkpoint: S26, 18 December.** The same Switch Lite RAM host
remains in use. Reviewed local Skrillex `19f53a8` (published metadata variant
`e1bda71c`, identical tree `3503f5a6`) passes S25's memory PCMPEQB path and
stops at register PCMPEQD, RIP `0x45b2ba`, bytes `660f76c0`. The actual static
runner is 926,936 bytes, SHA256 `7b60e42f90de5e1383891d59a32bc30f8c9f8ce1da7525da353ad88228f9117d`.
S26 returns raw 3 after 121,426,998 retirements / 29,291 calls, 163.61 seconds.
All 16 final GPRs, flags/defined mask, FX status/MXCSR, all 16 XMM byte arrays,
and bounded RSI/RDI probes are captured in runner.log. The RSI probe returns
zero bytes; RDI returns 64. Preserve that distinction without inferring an
empty memory buffer or a probe-failure cause. Existing telemetry is unchanged.
The sixteen-byte staging
capacity correction from S19 is retained; descriptor transfers stay ten bytes.
Prior sample traces remain unchanged observations, not proof of full SSE correctness.
Guest serial remains identical through `Run /init as init process`; init-body,
guest input/response and displayed `uname` remain unverified. After an initial
all-zero framebuffer capture, root changed fb0/state from `1` to `0` and
relayed the unchanged S17 guest serial to tty0. The next 3,686,400-byte capture
contains readable guest kernel text through `Run /init as init process`, with
193,518 nonzero bytes. The exact accepted export and derived image are retained;
the first corrupted serial export is preserved as a failed transfer. This is
S17 output captured before S18, not a new guest boot or init-body result.
The guarded VT helper has source approval and was not needed for this action.
The subsequently approved `796464f` continuation has only a hosted original-input
page-fault observation at `0x4e18ce`; it is not the runtime chosen for the
separate musl physical attempt below. Do not rerun earlier samples or deploy
the pending v2 host image merely for transport.
Exact evidence and commit mapping are in the [P0 report](docs/P0-PHYSICAL-LINUX-20261217.md).

An isolated [hosted x86_64 reference runner](docs/evidence/p0-reference-linux-20261218/README.md)
now reproduces the observed physical S21–S26 stop lines, all 16 GPRs,
instruction windows and exact UART logs. It also matches S24/S25 operand
windows and S25/S26 flags/FX/XMM fields, including S26's empty RSI probe.
It uses the same diagnostic gates
and pinned inputs, with separate receipts and no physical-acceptance claim.
For each newly approved source commit, start this bounded auxiliary run
promptly while the physical build/transfer/boot proceeds, then update prose.
Preserve physical raw receipts immediately and keep the two execution sources
distinct; the reference timing is not a hardware performance ranking.

The reviewed acceptance helper is hash-verified in Switch RAM at
`/run/p0/guest-accept-once95a3.sh`, but has not been executed. Actual BusyBox
syntax/applet/cut checks and synthetic local FIFO/parser tests have separate
receipts; no guest commands or acceptance result came from preparation.

### Separate musl input and next physical attempt

A fresh private musl 1.2.5 / BusyBox 1.37.0 build produces a smaller alternative
initramfs without changing `/init` or its generator. Independent clean
reproduction returns all nine steps successfully in 52.159 seconds and
reproduces the BusyBox and image byte for byte. The saved image is 118,215 bytes,
SHA256 `76702db13b3abcbac341b2cc5998bf0cc092649409f316500b76d45d5128eb08`.
The [recipe, image and complete build evidence](docs/evidence/p0-musl-shell-20261218/README.md)
are preserved separately from the original guest input.

One isolated hosted reference run using source `19f53a8` and this image reaches
the actual `/init` body and guest prompt. Its single explicitly authorized nonce
challenge returns standalone `x86_64`, `6.12.117-skrillex-p0`, arithmetic `346`,
the matching end marker and a later prompt. Raw prefix/request/response and
process/FIFO identity receipts are retained. The final raw124 is the configured
600-second GNU timeout after the successful response. Static no-input-plan
fields in the original result are explicitly qualified by the later one-write
receipt; preserve both unchanged. This hosted result does not qualify the Switch.

Root's next physical sample uses the already transferred native `19f53a8`
runner (`/run/p0/ld16-pcm2695a3`, SHA256 `7b60e42f90de5e1383891d59a32bc30f8c9f8ce1da7525da353ad88228f9117d`)
with musl image `76702db1`, the same kernel and existing RAM host. Its source is
distinct from candidate `796464f`, despite the latter's `pcmpeqd27` receipt
filenames. Await and bind its own launch, command-response, framebuffer and
raw status evidence before changing the physical acceptance fields. The v2
one-shot helper source and synthetic transport review are retained; they permit
bounded kernel output after an observed prompt but are not delivery evidence.
All 26 earlier physical sample records remain unchanged in this checkpoint.

The owner now explicitly requests physical x86-64 Linux execution on the Switch,
with launch, captured logs and focused fixes continuing toward an interactive
shell. Synchronize the current repositories and unfinished Codex work, integrate
Skrillex, and defer cosmetic UI work. Supported physical attempts are authorized;
working slot A and the common IPL must remain unchanged, with the established
rollback path retained. Real ownership, DMA, CPU/reset and launch admission
checks remain prerequisites and must not be bypassed.

The source branch `p0/physical-linux-20261217` starts at reviewed integration
`12c5ad8fd2e63def425c6a6b42ca98fda6c80d8e`. Git ancestry confirms that current
master `fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781` is already represented.
Do not merge the divergent older `codex/r228` branch wholesale.

Its first focused change adds optional `EXO_R228_PROFILE14_TRIAL_B=1` to an
existing Profile14 lab variant. It shares one journal-based policy between
fixed-asset admission and START: confirmed A, actual running B marker, first
B attempt only, and sequence room for remaining recovery. The selector requires
`EXO_AB_TRIAL_HOLD=1` and `EXO_CCPLEX_CHECKED_POWER=1`; omitted or exact zero
retains the original trial-A policy. For the existing cache/MMU diagnostic,
select it together with `EXO_R228_PROFILE14_CACHE_MMU=1`. This policy change
does not alter asset paths/digests, authorize LD16 memory, clear the CPU veto,
or confirm B. Independent source review and one separate clean ARM build were
completed at `0bc476334cb1cb2ce09554523d420c6a3e4775f0`. That result is
build-only and the new variant was not deployed for the L4T attempt below;
earlier firmware hashes are not receipts for this variant.

The initial source/build phase did not deploy the new Profile14 firmware.
Subsequent physical work now has separate evidence through the supported L4T
RAM-host path below. Do not assign a new Profile14 firmware hash or direct-path
approval to that launch. Distinguish a START ACK, A57 execution, the bounded
ELF4 checkpoint, cold guest Linux `/init`, and an interactive input/response
guest shell. Native AArch64 Linux and an emulated x86-64 guest are separate
results.

## First physical RAM-host evidence

[P0-PHYSICAL-LINUX-20261217.md](docs/P0-PHYSICAL-LINUX-20261217.md) records the
first physical launch through preserved Exoboot/L4T firmware and the private
`switchroot/p0-skrillex-20261217-v1/` prefix. Root observed Exoboot Launch at
2026-12-17 22:39:39 UTC and USB ACM COM3 at 22:39:50 UTC. The raw serial
responses identify Nintendo Switch Lite / Vali and ARM64 Linux 4.9.140-l4t,
verify all packaged inputs, and demonstrate a responsive **host** shell.

The actual Skrillex native AArch64 runner executes the x86-64 guest with a
1,536 MiB guest allocation. Sample 01 stops at its 64-call boundary after
1,453 retired guest instructions; sample 02 reaches its 8,000,000-instruction
cap in 8.90 seconds of captured host uptime, with 2,855 calls and 170,788 native
syncs. Both return raw status 3. Sample 02 prints the guest KASLR-disabled
message. Neither capture reaches guest `/init` or proves an interactive guest
shell. Sample 03 ended at the preconfigured 600-second TERM budget with raw
status 143 (host uptime 229.18 to 829.21 seconds). Its last printed counters
are 352,159,162 retired instructions, 44,866 calls, and 90,170,000 native syncs;
these are not exact totals at termination. Guest serial still has only the
KASLR message. The preserved complete raw archive confirms the status, uptime
and last progress values, without an unsupported-instruction stop. Do not
describe the timeout as a completed guest boot.

The complete raw comparison archive verifies samples 04–06 on the same
physical host. All reach the same 8-million-instruction endpoint as sample 02,
with 2,855 calls, matching RIP/memory/RCX fields, and byte-identical guest serial
output. Reference takes 10.77 s, regular native 16.33 s, and fixed native with
the existing two-way cache option 8.92 s, versus original fixed native 8.90 s.
The two-way run reports 143,746 native syncs versus 170,788. This does not
demonstrate a useful speedup for the cold-start problem or complete
machine-state equivalence. Guest `/init` and guest interactive input remain
unverified. A separate minimal x86-64 Linux source artifact was prepared
to reduce diagnostic cold-start cost. Keep the Ubuntu `fc6f2a37...` input
unchanged as the primary compatibility target; its boot is not completed.

Sample 07 executes that distinct Debian Linux 6.12.117-1 kernel, 1,168,384 bytes,
SHA256 `5e43f34f7364836e86267b5510000188c989d9117b08acf325db2f5ac85e7db7`,
with original fixed native Skrillex `366337e5`, unchanged guest initramfs,
legacy 128 MiB memory, no disks, and a FIFO plus `--serial-stdin`. It stopped
after 12,500,315 retired instructions / 3,268 calls / 48,162 native syncs in
10.53 seconds of captured host uptime (2449.70 to 2460.23), raw status 3.
The actual boundary is unsupported `FE /1`, bytes `fe4d00`, RIP
`ffffffff8104e8b2`. Pinned `vmlinux` disassembly identifies
`vprintk_store+0x342`, `dec BYTE PTR [rbp+0x0]`; RBP was not captured.
Guest serial is empty, with `/init` and interactive guest shell still false.
The complete archive and cumulative capture are attached to the P0 report.
An initial truncated host command failed in the shell parser before execution;
preflight confirmed absent sample/final-kernel paths. It is not an extra guest
boot. The exact 1,406-byte script was then checked by SHA and `sh -n`, and
the actual sample launched once. Preserve that failure receipt alongside the
later fixes and their distinct physical results.

Samples 08–09 retain the same minimal kernel, initramfs, legacy 128 MiB layout
and bounded command. S8 runs `f889b463` (ELF SHA `0f17ba97...`), passes the
FE-byte fix, and emits the actual Linux banner. It stops after 12,698,078
retired / 3,294 calls / 66,653 syncs in 10.75 seconds at `66 ff c8`, `DEC AX`,
RIP `ffffffff8105864e`, pinned `__srcu_read_unlock+0xe`. S9 runs the word fix
`2b44e5f0` (ELF SHA `bbfa5280...`) and advances to 12,876,659 retired / 3,315
calls / 91,093 syncs in 11.13 seconds. Its 855-byte guest serial includes the
command line, RAM map, early console, NX/APIC/PAT messages. Its actual new
stop is system-call or MSR fault, RIP `ffffffff816cca95`, opcode `0x0f`,
RCX `0x1b`; the cause requires the next focused source analysis. Both return
raw 3. Neither reaches guest `/init` or proves an interactive guest shell.
The zero-byte first word-runner transfer timeout is recorded separately from
the successful fresh transfer and one S9 guest launch. Complete sample 08/09
archives, cumulative captures, build/transfer receipts and scripts are retained.

The later pinned attribution identifies S9 as `RDMSR IA32_APIC_BASE`,
`check_x2apic+0x5`. S10 executes APIC-base source `c2c98e2b` (static ELF
926,768 bytes, SHA `161c6495...`) and passes that boundary. It reaches
20,384,135 retired / 4,519 calls / 602,239 syncs in 17.99 seconds, raw 3,
with 2,373 bytes of guest serial through RAMDISK/memory zones, APIC disable,
topology, clocksource and SLUB setup. It stops at `alloc_workqueue+0x29b`,
RIP `ffffffff8103e63b`, `41 f6 dc` / `NEG R12B`; the actual R12B value is
not recorded. Guest `/init` and interactive guest shell remain unverified.
The next reviewed NEG fix is `cfae3186`; S11 records its separate physical
outcome below. The failed source-import preflight before S10 is preserved as an
operator/source-object availability failure, separately from the successful
build and one actual guest run. No new SD operation belongs to this iteration.

S11 executes that NEG fix (static ELF 926,768 bytes, SHA `328c926a...`),
passes the prior instruction boundary and reaches a guest-kernel panic:
`Real mode trampoline was not allocated`. Its 3,589-byte serial log reserves
the first MiB and reports no sub-1M memory available for the trampoline in
legacy128. After confirming PID 694, executable and `/proc` start time 492124,
root sent targeted TERM; raw status 143 is an operator stop after the panic,
not expiration of the 600-second limit. Host uptime is 4921.24 to 5016.08
(94.84 seconds). Last printed counters are 116,162,062 retired / 16,288 calls /
7,040,000 syncs, RIP `ffffffff81135b00`; do not present them as exact totals.
The complete archive preserves `operator-stop.txt` with the logs/status.
Root has started a bounded existing profile16 / 1,536 MiB attempt with the same
runner, minimal kernel, initramfs and budgets; S12 records its completed result
below. Future image packaging must select the layout explicitly rather
than silently repeat the known legacy128 trampoline failure. Guest `/init`
and interactive x86-64 shell remain unverified; working A/common IPL and the
primary Ubuntu input stay unchanged.

S12 changes to the existing profile16 / 1,536 MiB mode with the same cfae3186
runner, kernel, initramfs and execution budgets. Profile16 also selects its
8:1 CPU/device clock, canonical-pair execution and boot-state/banked-memory
layout; do not describe this as a RAM-size-only comparison. The guest passes
the trampoline panic and reports `Run /init as init process`, then stops at
the pinned x86-64 BusyBox ELF entry + `0x1b`, RIP `0x004a659b`, bytes
`67 e8 bf 2a 00 00` (address-size-prefixed relative CALL). Exact target is
`0x4a9060`, return `0x4a65a1`; symbols are stripped. The raw result is 3,
121,284,085 retired / 29,264 calls / 13,407,424 native syncs, host uptime
5133.79 to 5293.50 (159.71 seconds). Its 5,269-byte guest serial and complete
archive are preserved. Kernel init-exec and actual user ELF entry are new
verified milestones. Guest init-script body and bidirectional shell remain
false; do not relabel the ARM64 host shell as that guest result. No actual
trampoline address was observed. The focused CALL fix and later physical
result belong to separate evidence below, and no new SD write belongs to S12.

S13 runs the reviewed CALL fix `a0a10b5b` (static ELF 926,768 bytes,
SHA `35eab094...`) under the same profile16 setup. It passes the CALL and
records 121,284,100 retired / 29,264 calls / 13,407,432 syncs in 161.38 seconds
(host uptime 5788.15 to 5949.53), raw 3. The next stop is guest page fault at
RIP `0x4a9089`, memory field `0x5f5f48`. Pinned BusyBox disassembly identifies
an eight-byte `MOV [RIP+0x14ceb8],RDI` into its ELF read/write `.bss`, outside
RELRO. Live guest page-table and fault-delivery state are not yet captured;
do not promote a suspected stale latch or other explanation to a proven cause.
The full archive and exact decode are attached. Its 5,269-byte guest serial
equals S12 byte-for-byte; the init-script body and guest shell remain false.
An outer-base64 evidence-export parsing correction is recorded separately,
with every raw artifact hash verified; it is not an extra guest launch.
Continue with focused fault-state diagnostics, preserving the existing guards
and bounded runtime. No new SD operation belongs to S13.

S14 runs diagnostics-only `5128110f` and reproduces the same BSS/PF stop,
121,284,100 retired / 29,264 calls / 13,407,432 syncs, in 163.75 seconds.
It captures CPL3 (`CS=0x33`, `SS=0x2b`) with `pf-active=1`, saved old frame
`0xfffffe0000002fd8`, one final-slice IRET, and error 6 for the user write to
non-present `0x5f5f48`; WP and NX remain enabled. Reviewed source analysis
identified the relocated outer-IRET frame leaving a stale internal PF latch.
S15 executes the narrow fix `8ccef3e3` (static ELF 926,768 bytes,
SHA `0aa70095...`) and passes that boundary: 121,308,081 retired / 29,270 calls /
13,415,840 syncs in 162.30 seconds, raw 3. The next unsupported instruction is
at user RIP `0x4a8045`, bytes `66 0f 6e 44 24 64`, memory MOVD. Its separate
focused compatibility fix and next physical result remain pending. The 5,269
guest serial bytes remain identical to S12–S14, ending in the kernel init-exec
message. Init script body and interactive guest shell remain unverified.
Exact archives, cumulative captures, build/transfer receipts, launch scripts
and the S14 fault-state record are retained. Both iterations use the same
profile16, kernel, initramfs and limits, with RAM-only transfers and no new
SD, working-A, common-IPL or common-firmware write.

Current P0 review branches are Draft [Exoboot #284](https://github.com/Garyu-tt/exoboot/pull/284)
stacked on #283 and Draft [Skrillex #1668](https://github.com/Garyu-tt/skrillex/pull/1668)
stacked on #1656. Both remain unmerged at this observation. This progress
record covers samples 01–15; extend it with later receipts rather than
rewriting the original observations.

Preserve the exact raw captures and historical build manifest. Its original
build-time false execution flags remain evidence of that earlier stage; the
physical observation is a new receipt. Do not infer direct bare-metal memory,
DMA, CPU-stop, or launch admission from hosted Linux execution. Working A,
common IPL, common firmware and both journal records match all 15 pre/post-stage
protected-file checks in the attached staging receipts. The post-stage live
A/B receipt confirms running/confirmed A, sequence 132, no trial and zero
attempts. B does not match its journal; keep it inactive until a separately
supported and authorized staging operation establishes a valid state. Do not
infer post-launch file hashes from a serial log. Cosmetic work stays deferred
while the guest init-script body and bidirectional guest-shell milestones are unresolved.

## Required working boundaries

The P0 shared trial-policy source changed legacy Profile14 firmware identities.
At exact head `2dff57c9`, push CI passed 68/68 workflows and pull-request CI
passed 71/72; the remaining Profile14 lab job compiled/linked successfully but
failed its stale `8ecee23e` SHA comparison, skipping later variants. The
[P0 CI receipt correction](docs/evidence/p0-physical-linux-20261217/nyx-ci-receipts/README.md)
reuses two matching completed Profile14 CI builds and the passing unchanged
default/profile7 pins. Only diagnostic and cache-v3 were built again at source
`47862dbe`, twice each; both pairs match BIN/ELF, with all four builds passing.
The workflow/test pins now use those measured identities. Old build and trial
records remain historical evidence. These legacy-mode images were not deployed
and do not authorize a trial of working A; the separate protected-A/trial-B
configuration and physical hosted-Linux results retain their own receipts.
No later full-CI result is inferred from this local pin correction.

1. **Keep the working slot A and common IPL unchanged.** Do not flash or replace
   either, activate trial A, or follow older R228/trial-A instructions. This
   owner now authorizes supported physical attempts under the P0 direction.
   The earlier B130 integration made no deployment, SD/device mutation, trial
   selection, reboot or CPU start. Its build receipts do not establish physical
   launch eligibility. Resolve the ownership, DMA and CPU/reset prerequisites
   of the selected path; do not use a successful build or historical approval
   to bypass them.
2. **Continue from the integration branches.** Exoboot development belongs on
   `integration/b130-shared-ui-20261217` or an isolated branch descending from
   its reviewed tip. The paired Skrillex branch is
   `integration/b130-ubuntu-20261217`, published for review in
   [Skrillex PR #1656](https://github.com/Garyu-tt/skrillex/pull/1656). Preserve
   the original `handoff/b130-20261217` baselines and all recovery branches.
   Do not force-move historical refs or overlay older snapshots onto newer
   integration code.
3. **Preserve the original handoff exactly.** Keep the original
   `B130-20261217-213655` package, bundles, snapshots, manifests and receipts
   unchanged. The original Windows location is
   `C:\Users\mIrbI\Documents\Exoboot-Skrillex-Handoff\B130-20261217-213655`.
   The imported material is under
   `/workspace/scratch/cab492c50379/handoff`. Store derived reports and new
   evidence separately from original inputs; do not rewrite old results or
   normalize historical files to make them match current source.
4. **Reuse completed evidence when inputs have not changed.** Do not repeat
   old hardware trials, long replay sessions, complete build matrices or broad
   test suites merely because a new agent took over. Identify the changed
   inputs or concrete unresolved risk, then run the smallest supported check
   that resolves it. Preserve failures and superseded attempts with their
   original source identities.

## Known source state

The fixed B130 pair is Exoboot
`965380620dc0f23f4b975fa1b462eb6da7cea4c9` and Skrillex
`704b7117047be380b02634d2673022a04a2b4084`. The current reviewed Exoboot
firmware source is `8ecee23e1cfec7d658bda75b9b80017c62e6e3f6`.
Commit `db0cc75a063965c29d437b6dd6b69cc43c550435` records measured pins,
build receipts and the corrected Windows runner without changing compiled
firmware or Companion inputs. Later receipt, documentation and CI pin commits
must identify whether they change product inputs before treating earlier
builds as stale.

The paired Skrillex PR head is
`366337e59c799df2ec7b2c2d0fc3b1fbcde3dc68`; its
[factory evidence intake run](https://github.com/Garyu-tt/skrillex/actions/runs/50155179606)
completed successfully. Keep that repository-specific intake result separate
from Exoboot CI and physical acceptance.

R03 `b0737db6` and the verified R04 product export are integrated. The canonical
13-file shared core is mirrored in firmware. The native owner is reached only
through authenticated management opcode `0x21e`, the existing session checks,
asset-idle admission and LD16 refusal. Do not create a second owner/USB worker,
remove these boundaries or automatically replay a mutation with an unknown
outcome. The double-delete on failed attach and profile14 tick/admission pause
bypass found in review are closed.

Both Companion and native Nyx expand **only** canonical `exoboot/home` by
hiding its hierarchy and joining that space to detail. Hardware and A/B slots
retain three columns even though they reuse Dashboard content. Preserve
hidden-control focus exclusion, width/scroll restoration and the shade's own
geometry. The nine built and executed Companion PEs belong to historical
source digest
`4124d13b48326212d7f5c2c1c0830799cade93b43167cb04a34b84ad9d60f3ec`;
Home changed only `ui.cpp` relative to the original 113 R04 frozen inputs. The
later portable-gate correction also changes `scripts/review_gate.py`, while
leaving compiled inputs unchanged. Keep historical freezes unchanged; the new
R20 and separate portable-gate freeze are described below.

The SMMU/TSEC/HOS guard and bounds fixes from `46ca19fe` are integrated as
`b6f26923`. Preserve early refusal before MMIO, explicit mapping failures,
allocator/window and address-width checks, and domain retirement after a
partial map failure. This is not atomic mapping rollback or independent
physical ownership. `8ecee23e` additionally fixes native Home and makes
`usbd.h` include `<stddef.h>` in default builds.

The 2,968-file snapshot inventory contains only 16 source files outside build
and cache output. Nine already equal B130, six are superseded, and the useful
ABI2 Make test registration is integrated in Skrillex. RTC/timebase work is
already in B130. Keep the newer common device clock, replay implementation and
memory checks; exact recovery branches exist for historical reconstruction.

## Evidence that is complete, and evidence still required

- [nyx-final-builds.json](docs/evidence/b130-takeover-20261217/nyx-final-builds.json):
  eight clean runs at `8ecee23e`, all PASS. Six configurations are covered;
  default and LD16 banks were repeated. Their BIN and ELF pairs match; map
  files contain different build paths. Nyx pins come from these results.
- [companion-reproducibility.json](docs/evidence/b130-takeover-20261217/companion-reproducibility.json):
  two clean builds at `b6f26923`, all nine PE outputs byte-identical. The
  Companion product inputs are unchanged at `8ecee23e`. This is
  `PASS_BUILD_ONLY`; later Windows execution is recorded separately below.
- [superseded-native-build-b6f26923.json](docs/evidence/b130-takeover-20261217/superseded-native-build-b6f26923.json):
  retain the failed default `size_t` build and cancelled diagnostic attempt.
  Do not replace them with the later pass or reuse that matrix as final proof.
- [windows-native.json](docs/evidence/b130-takeover-20261217/windows-native.json):
  Protocol, Package, SharedUi, Telemetry, Gateway and Zephyr pass on Windows.
  SyntheticHost initially failed the runner's outdated context-root
  expectations, despite exit code zero and all 12 `Ready` results. Preserve
  that failure. One retry passes after the reviewed expectations were corrected
  to canonical `exoboot/home` and `zephyr/system`. The product digest,
  executable, transcript and compositor-frame hashes are unchanged. No product
  rebuild or repetition of the six successful suites was needed.
- [windows-qa.json](docs/evidence/b130-takeover-20261217/windows-qa.json):
  all nine PE outputs have Windows runtime evidence. The actual offline main
  application passes scoped Home/Hardware/A-B/shade visual/UIA checks at the
  observed 120 DPI. Home F6/Tab/Left/Right focus is recorded as
  `2000/2002/2000/2002`; the main application exits zero via UIA `9003`.
  The telemetry fixture passes only startup and its five-second timer exit,
  also zero. The four authoritative frames are `home-restored`,
  `hardware-confirmed`, `slots` and `shade-on-home-confirmed`; `home` adds a
  valid maximized Home frame. Preserve the preliminary images and harness
  notes, but do not treat misleading exploratory filenames as route evidence.
  Full DPI/controller, screen-reader, all-control pointer and complete GUI
  matrix acceptance remain outside this result. The Exoboot continuation is
  [PR #283](https://github.com/Garyu-tt/exoboot/pull/283), from
  `integration/b130-shared-ui-20261217` to `handoff/b130-20261217`.
  Its current CI and merge status are recorded in GitHub and the external
  completion receipt.

Keep the hard CI gates. Update Nyx hashes/sizes only from exact final build
receipts; preserve runtime asset hashes/paths and historical trial evidence.
Build approval, Windows offline acceptance, GitHub check results and physical
acceptance are separate claims. Do not infer one from another. The local
runtime receipts do not establish an end-to-end 100 ms latency measurement;
native suite durations are process runtimes. The portable archive
SHA-256 is `f575fa3c225a4624b86b92c147da85c9fda4e1c04798d4f7508eb4eca6758c62`;
keep archive identity distinct from each executable's runtime scope.

## Post-publication tooling state

The [initial fa15f72b CI receipt](docs/evidence/b130-takeover-20261217/ci-initial-fa15f72b.json)
records 77/78 successful checks, with one UEFI route check failing three stale
implementation-shape expectations. The corrected test follows the shared owner
and extracted focus helper: 35 tests / 47 source references pass locally, and
all [three independent negative controls](docs/evidence/b130-takeover-20261217/uefi-contract-negative-controls.json)
fail by assertion. Production code did not change. Preserve the original failed
result; later-head CI status must come from its own GitHub observation.

The [next complete CI observation](docs/evidence/b130-takeover-20261217/ci-775e7617-visual.json)
at `775e761706c144d55208d2e30a45362c0e1e0cc6` records 69/70 successful push
runs and 74/75 successful pull-request runs. Both remaining failures are the
same visual step, reached after the corrected route step passed. The visual
assertions and C lifecycle mocks now follow the actual shared admission,
theme owner and legacy importer. The final local sequence passes: 35 route
tests / 47 source references, 46 visual tests (including 48 detail cleanup
permutations), and the config-commit fault matrix. Independent review and
negative controls are recorded in
[VISUAL_TEST_MIGRATION_REVIEW.md](docs/evidence/b130-takeover-20261217/VISUAL_TEST_MIGRATION_REVIEW.md).
The first local importer attempt stopped on an unrelated encoder indentation
warning. It is retained; the final test extracts the four actual importer
definitions and preserves all strict compiler flags. Production inputs,
firmware/PE artifacts and the portable archive are unchanged. Use the new
head's GitHub runs for publication acceptance, not the superseded failed runs.

The portable source-gate fix replaces host-dependent `Path` sorting with exact
relative POSIX-name sorting. Only that Python script changes among the 113
selected inputs. After independent review and the supported `--record`,
current [R20](tools/exoboot/companion/review/R20.json) points to
[B130-PORTABLE-GATE-REVIEW.md](tools/exoboot/companion/review/B130-PORTABLE-GATE-REVIEW.md)
with digest `e990ace6a81e38b5aa101b3c2b22fa3fc9d0ab0040fdf1d3e621c099fd567122`.
Linux `--check` and the actual
[Windows post-record check](docs/evidence/b130-takeover-20261217/portable-gate/windows-after.json)
both pass at source commit `a9744aa550aa0d7c1b0122ca19d1cd995f9fa2c0`.
Windows Python 3.14.5 also passes all five focused regressions; the checkout
is clean and no compiler, native PE or device operation was invoked. Use the new
[source-freeze-b130-portable-gate.json](tools/exoboot/companion/review/source-freeze-b130-portable-gate.json)
for current tooling. Keep the original integration/R04 freezes and all build /
runtime receipts at their historical `4124d13b...` identity. CMake admission,
the other 112 inputs and the nine compiled PEs are unchanged; do not rebuild or
repeat successful native/GUI suites merely because the aggregate gate digest
changed.

## Direct-path physical blockers and resolved decoder issue

The unresolved direct bare-metal work is independent ownership of the intended RAM,
exclusion of active display/inherited SMMU and other DMA users, and qualified
CPU/reset handoff. **A local pin is not ownership.** The high local pin and
bank geometry do not establish those conditions. Preserve the independent
`skr_linux_direct16_platform_owns` dependency and all refusal/link gates.
`memory_ownership_verified`, `all_dma_verified`, `cpu_stop_verified` and
`launch_authorized` remain false. Do not bypass these facts to produce a
launchable physical image.

The specific cold LTR/diagnostic VERW conflict is already fixed in B130 by
Skrillex `888f553cfa680d09b8a1fca7ab97e96ff59d22af`, with existing
`verify_diagnostic_group_coexistence` coverage. Do not reapply the fix, call it
an unresolved current defect or rerun a long cold replay for that old finding.
The preserved Ubuntu `/init` witness resumes a trusted checkpoint; full cold
boot, installation, and a persistent installed rootfs remain separate
milestones. The new physical ARM64 RAM-host and bounded Skrillex execution
above do not establish guest `/init` or interactive guest input. New
independent evidence is still needed to resolve the direct-path
ownership/DMA/reset blockers; unchanged historical trials are not progress
toward that evidence.
