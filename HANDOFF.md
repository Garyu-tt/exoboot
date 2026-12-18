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
