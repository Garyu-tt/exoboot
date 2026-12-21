# Latest checkpoint — 2026-12-19 16:09:12 Europe/Kyiv

**S35 is RUNNING at the retained observation. Do not relaunch or replace it.**
At 14:09:12 UTC / 16:09:12 Kyiv, validated observation 026 recorded
**1,149,564,884 retired instructions / 146,193 calls / 1,608.352813501 seconds**,
`final=0`, `accounting-fault=0`, no terminal fault and no raw-status/end record.
HTTP observations validate identity before and after reads but are not atomic.

This is the single launch from 13:42:15Z: actual runner PID 24167,
start 14055166, supervisor 23656, Switch boot
`6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`, sample
`/run/p0/p1-stock-amd64v1-s35-01/sample-35`. Command 0144 independently checked
actual `ld-linux-aarch6` process state R and the same start tick at 13:55:50Z.
Observation 013 at 13:56:12Z retained all five VirtIO-MMIO registrations,
including the GPU at `0xf0003000` / IRQ 9. Registration does not establish DRM,
a display manager or guest-rendered output.

The frozen native09 source/runtime/package pins and all eight physical CPU
passes below remain in force. Source `df4adc4b074d9fbe96ec29cff298e11bec175c58`,
tree `c96942e46fef49eeeed87a64275fe843457df393`, runtime SHA256
`fb8a4596ec982a44f02a414ac8a626ac1b82ce351cbeb80284e4d49d4681306b`.
No rebuild or runtime replacement is part of this observation. The original
Ubuntu, slot A, shared IPL and SD are unchanged. KDE, guest-rendered frames,
full AMD64-v1 qualification and S35 passage beyond S34's final LEA are not yet
established. No capture signal is recorded in this checkpoint.

Root remains the sole hardware/USB/serial/guest operator. The retained serial
boundary is **0144 / cursor 229770**. **Read the live queue before choosing any
next number**; later commands may exist. The detached observer belongs to
WSL PID 57626 / start 8135294 / boot 099d7ab4-fe97-48db-b7f3-46d2128d2af7,
`p0/p1-s35-2645-01/observation-loop-01`. It keeps the earlier 60 s interval,
240-observation/4h bounds and stop-on-first-error/status rule. Read owner/latest,
actual process identity and terminal records before acting. Never restart an
uncertain observer, relaunch S35 or unmount its active COW blindly.

Future closure handling is prepared, not executed: exporter
`tools/p1/export_closed_s35.sh` and local verifier
`tools/p1/verify_closed_s35_archive.py` require actual observed raw status/end
UTC and exact native09/sample provenance. The exporter has 26 offline controls;
the verifier has 47 synthetic-archive controls; both have independent source
reviews. Their outcome constants remain unknown. The exporter first requires
absence of all four registered owners and guarded COW identity. A successful
local verification establishes archive-record consistency; it cannot observe
physical process absence. See [closure preparation](docs/p1-s35-archive/HANDOFF.md).
No final S35 archive, closure or guest acceptance is claimed here.

The original-guest diagnostic corpus is ready for later fault attribution.
Host-only extraction preserved the 3-GiB image's exact hash/identity before and
after and completed 21 commands successfully. Seven artifacts include systemd,
its two libraries, libc, loader, System.map and kernel. The exact result SHA256
is `e025987d4247c58614816e9c7b502813e5514a4c8aa7a01020db1f5136350573`.
Original kernel extraction yielded ELF SHA256
`f883f62f6ac4bc06f4e295f74f16fccf10eece84c249aee772b4297a70ddf390`.
These are preparation records; no guest code fixture bytes are published.

Read-only maps cover actual MMIO/graphics configuration and checkpoint APIs.
The PCI-probe message alone is not a GPU blocker; full machine save/restore
is not available in native09, and a COW/serial archive is not a CPU/RAM
checkpoint. Exoboot Actions at the previous public head 95526515 completed
68/68 successfully. CI for any later publication must be checked separately.

Raw observations, exact corpus metadata, source reviews and that CI snapshot:
[docs/evidence/p1-s35-running-diagnostics-20261219](docs/evidence/p1-s35-running-diagnostics-20261219/HANDOFF.md).
The full earlier physical/build/S35-launch evidence remains in
[docs/evidence/p1-native09-physical-s35-20261219](docs/evidence/p1-native09-physical-s35-20261219/HANDOFF.md).
All checkpoints below are historical and superseded where they disagree.

# Historical checkpoint — 2026-12-19 15:44:24 Europe/Kyiv

**S35 is RUNNING as observed. Do not relaunch or replace it.** It started
once at `2026-12-19T13:42:15Z` (15:42:15 Kyiv). Actual runner PID `24167`,
start tick `14055166`, supervisor `23656`; unchanged Switch boot
`6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`. Command 0140 checked actual
`ld-linux-aarch6` `/proc` identity and the correct native09 runtime argv.
At the subsequent 13:44:11Z bounded observation, raw status/end time were
absent, no terminal fault was seen, and progress was **168,242,666 retired /
20,542 calls / 104.477472929 seconds**, accounting-fault zero.

Sample: `/run/p0/p1-stock-amd64v1-s35-01/sample-35`. Original kernel, initrd
and compressed Ubuntu root are unchanged. The exact pinned launcher keeps
guest 1536 MiB, fresh COW cap 128 MiB, startup 280 / steady 24 MiB,
GPU shadow 256 MiB, host 128 + capture 8 MiB, no CMA/cache credit, and the
existing 8B retired / 1.1M calls / 14,400s bounds. Final admission retained
34,803,712 unreserved bytes. A slot, common IPL and SD remain unchanged.

Native presenter opened NVIDIA Tegra X1 (rev B) (nvgpu)/integrated with
`cpu_upload=0` / `readback=0`; capture is configured for actual PID 24167.
No SIGUSR2 has been sent in this checkpoint. KDE, guest-rendered frames and
S35 execution beyond S34's terminal LEA site are not yet established.

The actual detached WSL observer is PID `57626`, start tick `8135294`, boot
`099d7ab4-fe97-48db-b7f3-46d2128d2af7`, checked at 13:44:24Z. It lives at
`p0/p1-s35-2645-01/observation-loop-01` in the laptop continuation workspace.
Its first observation passed identity checks; 60s interval, 240 observations /
14,400s maximum, stop on first error or raw status. HTTP port 26388, ACL
172.31.0.1, TTL 16,200s; positive ranges only. The observer does not control
the guest. See `docs/p1-s35-observer` for the sealed wrapper and offline review.

Root alone owns USB, serial and guest lifecycle. **Read the live queue before
choosing the next command number**, and read `owner.json` / `latest.json`
plus actual process identity and terminal records before acting. Commands
0139/0140 are the retained launch/identity boundary; the coordinator had
advanced the queue to 0142 by this checkpoint. Later commands may exist.
Never restart an uncertain loop, unmount an active COW or relaunch S35 blindly.

Native09 completed once at 13:11:58Z: all 136 command outcomes and 272 output
streams verified, including 31 expected nonzero controls. Source
`df4adc4b074d9fbe96ec29cff298e11bec175c58`, tree
`c96942e46fef49eeeed87a64275fe843457df393`; builder
`e9e456beee1d167c19909f8da9726dae9f64bbc1`, tree
`a9949e03b333b7437e86527e5e508ffd2e97d098`. Runtime SHA256
`fb8a4596ec982a44f02a414ac8a626ac1b82ce351cbeb80284e4d49d4681306b`;
package SHA256
`278c65edcb655ac17908334469bb48de0625dbfa62116edc37cc10dce8516093`.
Transfer allocation 21,536,768 bytes is within 32 MiB. Do not rebuild the
frozen artifact to continue this sample.

All eight sealed native09 CPU controls passed on the physical AArch64 from
13:32:45 to 13:32:51Z: raw zero, empty stderr, exact audited stdout, nice 19
launch owners, unchanged closed-S34 state and preserved CMA. The independent
review verified the complete 138-file export. LEA passed 2,361 cases and
45 fetch controls in modes 0 and 1, plus seven refusal controls. This CPU
gate does not establish complete guest boot or AMD64-v1 qualification.

S34 ended naturally at 02:08:47Z, raw 3, after **4,002,764,588 retired /
497,125 calls**, with original initramfs complete, original `vda` mounted
read-only, and rootfs systemd PID 1 inserting `autofs4`. Its terminal bytes
`67 8d 51 ff` at original libc offset `0xc7aaf` motivated the pinned LEA fix.
The full sample and COW remain preserved off device. After fresh backup
verification, command 0134 normally unmounted the closed S34 COW; 0135
removed only the redundant old presenter tar whose gzip decompression hash
was already verified. The retained source guest inputs were unchanged.

Full new evidence, physical raw outputs, original serial receipts, RAM
offload records, independent reviews and exact identity are in
[`docs/evidence/p1-native09-physical-s35-20261219`](docs/evidence/p1-native09-physical-s35-20261219/HANDOFF.md).
Earlier build/pin details remain under `docs/evidence/p1-native09-pins-20261219`;
closed S34 proof remains under `docs/evidence/p1-s34-rootfs-systemd-20261219`.
All checkpoints below are historical and superseded where they disagree.

# Historical checkpoint — 2026-12-19 01:40 Europe/Kyiv

**S34 is running on the physical Switch. Do not relaunch or replace it.**
Started2026-12-18T23:36:13Z; supervisor30715; actual runner31202,
starttime8978916; unchanged boot6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6,
serialNXV-2889FE3E-2FFA0E. Root alone owns USB and guest lifecycle.
Last queued command0114 read thermal labels; next0115. Command0112 added the
host-boot-id HTTP link;0113 confirmed the same actual runner and healthy host.
ACM capture remains laptop serial-11-ncm-wsl.

Physical sample: /run/p0/p1-stock-amd64v1-s34-01/sample-34. Both parent and
child admission preserved guest1536MiB, COW128MiB, startup280/steady24,
GPUshadow256, host128+capture8, no CMA or cache credit. Prestage also
reserved32MiB for transfer. Original kernel/initrd/root and input devices
are unchanged. Limits:8B retired,1.1M calls,wall14400s,retired-instruction clock.
Fresh separate COW is mounted; do not unmount while this guest is active.

First observed40,053,075 retired/4890calls after27.301778428s. Later positive
HTTP range observed172,245,455 retired/21030calls after190.259716490s,
accounting-fault0. Original userspace and KDE are not yet qualified in S34.
Native renderer really opened NVIDIA Tegra X1(rev B)(nvgpu)/integrated,
cpu_upload0/readback0. Capture configured with actual PID31202,RGBA3686400B.
No SIGUSR2 has been sent. Require fresh Plasma and resource-present evidence,
revalidate PID/start/boot/argv/runtime, then one capture; never signal S33.

HTTP26380 exposes selected sample files only, ACL172.31.0.1,TTL16200s.
HEAD Content-Length and positive Range bytes=start-end work (206 with exact
Content-Range); suffix ranges are ignored (200), so never use suffix tails.
Root owns all HTTP reads. A pinned bounded observer now runs independently on
the laptop: p1-s34-stage-bbd0941-01/observation-loop-01, ownerPID27323,
starttime3176399, WSLboot099d7ab4-fe97-48db-b7f3-46d2128d2af7. Its actual
process identity was checked after the launching tool returned. Started
23:57:42Z;60s interval,120 observations/7200s maximum, stops on first error or
raw-status without controlling the guest. Read latest.json and owner.json;
never restart an uncertain loop blindly. Full chunks/logs are in that directory.
At23:57:42Z S34 had736,985,369 retired/91736calls and registered VirtIO-MMIO.
No terminal fault/status. Earlier manual observations remain in sibling
observations/. Full source journals stay on equipment. See observer-loop-launch-01.json.

Native06 built once and audit-v3 PASS:97 commands/194 log hashes, exact source,
all mandatory gates and transfer allocation20217856B (<32MiB) verified.
Skrillex source7ab2dba946c5c89ef3e161faefe6e0fb8d29e134, tree
 e1fb77286f669dc231e791ead0aaff059b0da1b8; builder668d9dead2fadbdea3a206fd9b15a5b18c15f70d.
RuntimeSHA4c65312c115d0bdb65d4b6386d306d445dd9a66af54786e7682488037737476d.
LauncherSHA9f10bcbfba2a20988021ea5c466e804a3a2b7f707ccb27c360879b0f275a405a,
published4986de43018233ca804a35d74c0cd9b47ca7848a. See native06-pins.json and
docs/evidence/p1-native06-build-20261218 for every artifact/source/build seal.
Laptop p1-runtime-probe-bbd0941-06 is immutable; no rebuild is needed.

Before S34, the exact native06 PF control passed physically23:23:19Z,
reference/native markers once,raw0,empty stderr,nice19. Full26-file evidence
archive445026B SHA771d803a4230fc45fdc9417808f095d94c0a9061c29297784048e0acc6edefa1
is fsynced/rehashed on laptop p1-native06-evidence-bbd0941-01; see its root
physical-evidence-01.json. The S34 source includes PF continuation, precise
SSE addresses, optional clock support and bounded final-fault diagnostics.
The parked cache observer remains excluded; its separate follow-up is offline.

S33 ended itself22:41:42Z/raw3 after original Run /init announcement and then
__put_user_8 PF. Complete56-file sample/COW archive02 is verified on laptop;
COW tmpfs normally unmounted0097, unused exact native03 runtime/archive
removed0098 after full backup. S32 initrd, S33 sample/native04 runtime, A slot
and IPL remain. Native05 reciprocal control also passed physically; its full
49-file archive is independently verified. All earlier failed attempts remain
recorded; neither S33 nor unchanged native05 should be rebooted.

## Historical checkpoints below (superseded by the latest checkpoint)

## Earlier physical state — S32 STOPPED, S33 preparation

S32 ended2026-12-18T20:53:18Z, raw143, after identity-checked SIGTERM of
runner18197/start7821507. This was an intentional stop before /init because
the independent stock hosted probe reproduced glibc rejection from the same
unknown CPUID vendor. It is not a physical observation of that later rejection.
S32originalroot/base/kernel/initrd remain unchanged; full sample and COW are
being sealed and copied to the laptop. First export attempt was invalid20-byte
gzip because this BusyBox tar lacks-T; preserve failedexport-final-01. Second
export uses explicit filenames underexport-final-02/port26368, TTL900.
Root sole USBoperator; last queued command0071. No guest currently running.

The original-byte loader witness reproduces unknown-vendor skip ofCPUID1:
raw/usable stayzero andISA0. Experimental GenuineIntelvirtualCPU fix542bfa2
passes the same originalbytes with unchanged0780a171 mask andISA1. Default
CPUID .text remains byte-identical. Full initializer witness integrated51fe776;
new native build must run its AArch64 gate. Intelkernelpaths require0x8b revision0
and architectural#GP for unsupportedMSR probes; repo_state owns these fixes.
No whole-guest restart until these controls and sealed new runtime are ready.

## Next runtime cache selection — 2026-12-18

The runtime builder now accepts explicit `--native-cache direct|two-way`.
Default remains direct. Both use the same128 slots,64KiB slot stride and8MiB
fixed executable arena. The selected flag is applied to both the fresh cache
prefix/alias qualification binary and the integrated runtime; every output
manifest/receipt records the geometry and selection. Two-way is a candidate
for a subsequent physical trial, not a change to active S32. No performance
claim follows from option availability. An independent exact-source AArch64
comparison is running in isolated laptop directoryp1-cache-two-way-bbd0941-01.
Syntax/CLI validation passed; a complete pinned runtime build remains required.

# Skrillex × Exoboot continuation

Updated 2026-12-18 (Europe/Kyiv). Coordinator: Proshka, sole physical USB operator.

## Goal and verified blocker

Run an unchanged x86-64 Linux distribution through Skrillex on the physical
Nintendo Switch, reaching real KDE Plasma with input, then acceleration and cold
boot measurements. Keep the existing A slot, common IPL, guest input images and
accepted S27 shell baseline.

Physical S31 reached the original Ubuntu `/init`; the original glibc rejected
the CPU ISA level, then PID 1 panicked. The later identity-checked SIGTERM is
host raw status 143. The separate completed honest-CPUID hosted run stopped at
`Giving up, no FPU found and no math emulation present`. These experiments are
complete and must not be repeated without a changed CPU candidate. Guest frames
and KDE acceptance remain zero.

## Recovered source

- Skrillex continuation PR #1704 remote `b250fdb1a601aca5d02d2c114ba982b0dd514b5e`.
  Local integration `0130767`, exact tree `03147b4fe627597056cb48ede29893fad0dc8f43`,
  `/workspace/scratch/36b210e80f6e/skrillex`. Qualified memory x87, ext80 library,
  MMX shifts/multiplication and earlier CX8/MMX/SSE work are already integrated.
- Exoboot continuation PR #290 remote `d1e4590d0afb04d282f4570fb47aee8145093ee5`.
  Local integration `e0d1d40`, `/workspace/scratch/36b210e80f6e/exoboot`.
- Default branches are behind this continuation. Component PRs #1710/#1712/#1714
  are represented in the integration; do not merge them blindly.

## Live physical observation in this continuation

Existing `serial-11-ncm-wsl` capture is connected to device
`NXV-2889FE3E-2FFA0E`. Command `0047-continuation-live-state.txt` was sent once
(SHA256 `0e8125ef7a4a9cc4762ffa350b44ee0bfcf5ef63891ede3db910d1276f9fa7f6`).
Device response at 19:31:19 UTC: boot ID
`6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`, AArch64, no running Skrillex/presenter,
MemAvailable 3,222,756 KiB, existing S31 completion status 143.
Full UART and receipt remain on the laptop in
`C:\Users\mIrbI\Documents\Exoboot-Skrillex-Continuation\cab492c50379\p0\serial-11-ncm-wsl`.
Read live queue before choosing the next number (last sent 0054).
Do not open another ACM owner or change the USB transport.

## Active work, no duplication

| Lane | Owner | Preserved workspace |
| --- | --- | --- |
| x87 arithmetic, rounding and comparisons | handoff_audit | `/workspace/scratch/2c4a84bc3181/skrillex-x87-arithmetic`; inherited WIP preserved as `ce37321` |
| MMX LOCK and memory addressing | repo_state | `/workspace/scratch/bbd0941aa1fa/skrillex-mmx-recovery`; original pending patch preserved separately |
| SSE unmasked exceptions | sse_baseline | `/workspace/scratch/2c4a84bc3181/skrillex-sse-unmasked` |
| x87 environment/control state | coordinator | `/workspace/scratch/bbd0941aa1fa/skrillex-x87-controls` |

Keep full tests/logs on disk and report only changes, failed controls and final
counts. Cross compiler exists in laptop WSL Ubuntu. Next hardware step is a
fresh immutable combined CPU test package on the actual Switch; a new full
guest boot requires a changed, explicitly identified CPU build. No new desktop,
guest frame, acceleration or cold boot result is claimed by this checkpoint.

## Physical checkpoint and next build

Physical CPU instruction snapshot ac016239 / tree4f4e9d passed on Switch;
full receipts and checksummed logs are in docs/evidence/p1-cpu-resume-bbd0941-01.
This supersedes the pending CPU package action above, not the original S31
stock guest result. The next local source also adds scalar/packed numeric
conversions, register state, floating comparisons, packed integer arithmetic,
and partial remainder support; it needs its own build and physical evidence.

The native builder now accepts an explicit experimental-amd64-v1 CPU profile.
It is an incomplete-ISA fault-finding probe with an unavoidable stderr marker,
not release CPUID promotion. All receipt forms record this limitation. The
conservative default is unchanged. The new profile must preserve the original
guest and use a fresh bounded COW. Recompute target memory admission from live
MemFree minus CMA; do not copy S31's earlier capacity result.

S32 launcher prepared in tools/p1/launch_stock_compressed_s32.sh, with runtime
pins explicitly unset until the full native build completes. It reuses the
resident immutable S31 base, fresh128MiB COW and expanded original CPIO.
Prestage now reserves208MiB total host/staging (128+80), not168: measure the
actual new archive+extracted runtime and38792704-byte initrd within80MiB.
Final CPU source remote9ace70f9b95ead2a92737a22553479ff3855102e equals local
202587a/tree489fbd9debc4ce680751f55ba5e2df3a1c1bd89a. Cross-build is owned by
repo_state on laptop only; physical operations remain root. Hosted olderac46
stock probe was launched independently at20:08:51UTC on Yoda Linux.

## ACTIVE physical S32 — do not relaunch

Actual guest start2026-12-18T20:23:19Z on Switch, boot6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6.
Supervisor17738; native runner18197, proc starttime7821507. Exact runtime
source9ace70f9/tree489fbd9d; runtimeSHA559fc83d... . Latest partial checkpoint
is docs/evidence/p1-stock-amd64v1-s32-20261218/live-checkpoint-01.json.
At20:36:56UTC the owned native guest had440633018 retired in808.84s, no final
stop or frame observed in the bounded tail; kernel initialization continues.
Final live memory gate left54976512 bytes unreserved, all515072KiB CMA kept.

Initial launch invocation0061 was refused before sample/COW creation because
launcher expects initrd.img while staging used initrd.expanded.cpio. Command0062
verified the bytes, preserved the refusal log, and made a hardlink: both names
are inode1:48190 with2links, no extra37MiB allocation. Actual once-only launch
was0063. No failed guest run was repeated. Preserve both invocation logs.

Last USB command0066 starts a bounded read-only HTTP export of selected live
logs on172.31.0.2:26366 for1800s; no new ACM owner or network setup. Bounded
reader tools/p1/read_stock_probe.py uses explicit byte ranges (BusyBox does
not implement suffix ranges), saves every snapshot on laptop under
p1-s32-stage-bbd0941-01/observations. Use the existing read_stock_probe_v2.py
there; never infer completion from an old tail. The full original logs remain
on Switch under /run/p0/p1-stock-amd64v1-s32-01/sample-32.

Next CPU candidate adds MOVDQU/MOVAPD/SHUFPS/MOVNTDQ and measured STOS/MMU
optimizations; these do NOT change active S32. Check existing hosted ac46 probe
before proposing repeat experiments; compare any unsupported opcode against
newer source first. Native fixed-cache2way qualification is separate work.

## S33 native04 sealed; physical launch still pending

S32 ended2026-12-18T20:53:18Z with raw143 after an owner-requested stop,
not an observed physical /init failure. Its last periodic retired897305703.
The full43-file final archive and exact128MiB COW were transferred, extracted,
fsynced and rehashed on the laptop (see S32 verified evidence). USB0073 then
normally unmounted only the closed owned S32 COW tmpfs after hash/PID checks.
The complete archive remains on Switch and laptop; no S31 base, SD or A slot
was changed. Last issued USB command0074. No physical guest currently runs.

Native04 completed2026-12-18T21:20:34Z. Source b3a033fa20ade974e2ad7276a0cd155670b989cc,
tree bb04096c8d3f56e8f28767d70463ab4d6754a1c3; builder59c530516ad567b4f9e3d3287c8bc563ea9e68d1.
The experimental virtual Intel vendor enables original glibc2.39 leaf1
initialization; MSR0x8b and precise guest #GP recovery qualify both the
reference and native paths. The original loader and five-flag MSR gates pass.
See native04-artifact-audit.json for all hashes and25 regular/4 symlink audit.

S33 launcher pins the601112-byte binary81d08ef4..., manifest3ee082c4... and
sums58137c22... . Archive6746652 bytes SHA3638012a1f7aaf9d579776e2a8444ef2704b1ecaa47a7836e87d8a608c9ffa52.
Page-rounded archive6750208 +regular files8953856 +control4194304 =19898368
bytes, within the full32MiB transfer reserve. Original expanded initrd is
reused in S32; no copy is required. Preliminary USB0074 memory admission fits
with20647936 bytes remaining, all CMA excluded; actual prestage/poststage and
child admission are still required. S33 root exists with preliminary checks
only: no sample, runtime or COW has been created. Next is sealed transfer and
once-only launch. Do not treat preparation as physical execution or KDE.

Hosted b3a033 candidate is prepared but UNLAUNCHED: VM available3.3GiB fails
its unchanged4GiB guard. Leave unrelated services alone. Physical S33 is the
primary next experiment. See graphics acceptance handoff for exact existing
root serial autologin, Plasma session and framebuffer evidence limitations.

## ACTIVE physical S33 — do not relaunch

Actual start 2026-12-18T21:28:03Z, Switch boot6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6.
Supervisor19728; native runner20200, proc starttime8209942. Source b3a033fa,
tree bb04096c; binary81d08ef4; launcher9c1b6b2e (Exoboot ac049319).
USB0075 prestage passed with19468288 bytes unreserved, USB0076 transferred
and verified the sealed archive/members; USB0077 launched exactly once.
USB0078 exposes only selected live logs on172.31.0.2:26372 for7200 seconds,
with peer ACL172.31.0.1. No USB/network reconfiguration or new ACM owner.

At21:28:53UTC the native guest has60082515 retired in41.415s; no stop or
resource frame yet. Original kernel reached RAMDISK initialization. Native
presenter opened NVIDIA Tegra X1 (rev B),720x1280 rotated90, cpu_upload0,
readback0. The memory observer recorded all515072KiB CMA free. This confirms
execution/presenter initialization only; /init, Plasma and input still pending.
Full logs remain on Switch; bounded retained snapshots on laptop
p1-s33-stage-bbd0941-01/observations. Read with existing S32 read_stock_probe_v3.py
plus --port26372 and the S33 observation root. Do not mix S32/S33 logs.


## Future runtime gate: legacy reciprocal instructions

The next experimental build requires the exact full-profile RCP/RSQRT gate
under AArch64 QEMU before packaging. The marker requires API59160, guest23664
and faults72: both reference and generated-native passes must run. Source
c6e936090dc7676cd1d82a3ee2c4057ddb241b93 already passed this gate independently
in the isolated laptop p1-sse-approx-bbd0941-01 build, binarySHA
cb0e1ec88bc927570bccd0fc583a67e0f6c9b055010f4a8097d6f18264c6c9c4.
This is qualification of the named instructions, not full baseline/physical
acceptance. The shared float noncanonical-address refusal remains documented.
The currently executing S33/native04 bundle is immutable and unchanged.

## 2026-12-19 recovery: technical cancellations, active S33, qualified05

Owner explicitly confirmed that cancelled tool calls were a technical fault,
not a stop request. Recover autonomously through available channels; only
irreversible risk, equipment danger or a required physical action needs owner
intervention. Root laptop read access recovered2026-12-18T22:11:45Z.

S33 was NOT restarted: runner20200/start8209942, same start21:28:03Z/host boot.
Latest recovered snapshot:1261666775 retired /2612.292522337s, no stop/frame;
original kernel loaded certificates and registered fscrypt. All515072KiB CMA
remain free. Last USB0080 is only a fresh identity/argv/binary-hash read.
Original native04/b3a033 binary and S33 sample remain immutable. Continue
existing HTTP26372 bounded observations; don't infer completion from an old
tail or send SIGUSR2 to S33 (its binary has no capture handler).

Native05 completed once22:06:08Z; independent audit-v3 PASS,80 commands and160
log hashes. See docs/evidence/p1-native05-qualification-20261219. Archive
6782811B SHAaf40494b016a53263ca8bc76d1a9739879b12ad0ab5ffc854e31a7ad17513e3c;
binary602072B SHA801b089f31d9577c189ceae8c89c4b3fc68ddc50445df8d5ec942f4ac7c490b7;
manifestSHA66997d560f4a40c6052648622ace94f1f5f516b80854cc6c77c928e71e943cf8;
sumsSHA7f459f1a521a214f1d24484078cecc198998f816315cdc10ce13ff851d0352b7.
Page-rounded archive/members +4MiB allocation is19968000B (<32MiB). No
physical05 run or capture is yet claimed. All files remain in laptop
p0/p1-runtime-probe-bbd0941-05/build-01; driver18633/builder18729 exited.

Offline S34 preparation must reserve an additional8MiB if capture is enabled;
predecessor S33 outcome/end must come from actual completion, not a guess.
Only root operates USB/physical lifecycle. Agent prepares a bounded CPU-only
physical control and S34 template; no competing full guest may be started.

Future CPU fixes are separate from frozen05: SSE address#GP/#SS2666ed4 in
skrillex-sse-address-faults; host-clock6322383,5ac2a4d,ce3d34e in
skrillex-host-clock. SSE agent qualifies their isolated combination onARM.
KDE, graphics/input acceptance and hardware performance remain outstanding.

## S33 terminal result: original init invocation, uaccess page fault

S33 completed on its own at2026-12-18T22:41:42Z, raw status3; it was not stopped
or restarted by root. Both original W+X page-table checks passed. Kernel serial
announced Run /init as init process atguest228.088268s, then the runner stopped
with PAGE_FAULT/status10 atffffffff821f2f9d (__put_user_8+0xd, MOV [RCX],RAX),
address000071c5c4d7a068. Final2211316985 retired,277037 calls,4416.775373679s;
accounting-fault0. Initial original userspace execution is not yet demonstrated.
See terminal-observation-01.json in the S33 evidence directory.

Only two clear frames, no resource frame; virtio block read12288B, written0.
At22:41:26Z CPU46C/GPU45.5C/maximumreported55C, battery97% charging, frequency
1963500kHz unchanged. Full sample/COW backup is the immediate next operation.
USB0082 was only this health read; next queue0083. Native04 files are preserved.

The exact uaccess instruction is supported. Agents are checking a retained
page_fault_active latch and supervisor IRET-frame relocation. This path is the
same in native04/native05, so a full unchanged native05 reboot would repeat a
known unresolved failure. Complete its separate physical reciprocal control,
then qualify the causal correction before choosing the next full-runtime pin.
S34 launcher remains deliberately unresolved; do not merely fill its predecessor
pins and launch the known affected candidate. No guest patch is authorized.

## Native05 physical CPU gate and native06 preparation

The physical reciprocal control02 passed22:56:04Z, raw0 and exact
API59160/guest23664/faults72 marker, verified nice19. Its isolated reference and
generated-native paths ran on Switch; this is not full Linux/graphics acceptance.
Attempt01 remains immutable: missing nice applet, raw127, CPU never executed.
All AS32MiB/stack1MiB/CPU30s/wall60s/host128+control40MiB bounds stayed fixed.

Full S33 archive02 is now downloaded, file-fsynced, extracted and independently
rehashed on the laptop:56 files,136976884B including complete134164480B COW.
Archive489296B SHAaee3c6f1136a23df89db0f1b0cd5c3f9c31b32fcf423fd89f4ea3f5dab911aec;
COWSHA4135eac2e9507f8182d97c1de485bbb38e4a081755f21d794e58de2e6a47b8f7.
See S33 final-archive-02.json and laptop p1-s33-stage-bbd0941-01/
s33-final-verified-handoff-02. Failed export01 is retained: tar materialized the
sparse COW blocks400->262040 without any content/time/inode change. Export02
kept strict before/after checks and reserved432MiB including read allocation.

Next integrated builder SHA6ae5f2ff0acf353bd5a5b9d9f2d447c9776997d0fae802a125645e83821077be
requires fresh full-profile PF continuation/SSE address/clock/final-diagnostic
ARM gates plus actual linked CLI controls. Native capture archivec4e33f0a is
unchanged. CPU correction f9bd549 and its source-specific ARM evidence are in
Skrillex; source/builder must be frozen together before native06. No cache
observer or live replacement of previous runtimes is part of that candidate.
