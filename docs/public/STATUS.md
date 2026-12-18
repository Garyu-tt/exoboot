# Development status and evidence

[English overview](../../README.md) · [Русское описание](../../README.ru.md) · [Roadmap](ROADMAP.md)

**Snapshot: 2026-12-18.** This ledger describes the state inspected for the public
presentation. It does not merge an integration branch into `master`, promote a
build into a release or convert a component test into whole-system acceptance.

## Source lines

| Source line | Inspected revision | What it represents |
| --- | --- | --- |
| Default `master` | [`fbf9cde4`](https://github.com/Garyu-tt/exoboot/commit/fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781) | Public baseline, last inspected commit dated 2026-12-13. |
| Shared visual R02 | [#276 / `802e6179`](https://github.com/Garyu-tt/exoboot/pull/276) | Console/Web/Connect shared vectors and interface work; open review branch. |
| Companion R02 | [#277 / `aaa0acc8`](https://github.com/Garyu-tt/exoboot/pull/277) | Native Windows client implementation and Windows evidence; open review branch. |
| Visual R03 | [#280 / `b0737db6`](https://github.com/Garyu-tt/exoboot/pull/280) | Optional shared Web theme and desktop corrections; open review branch. |
| B130 shared integration | [#283 / `12c5ad8f`](https://github.com/Garyu-tt/exoboot/pull/283) | Shared UI integrated with B130, host/build evidence and later Windows captures. |
| Physical P0 | [#284 / `711f21f9`](https://github.com/Garyu-tt/exoboot/pull/284) | S27 physical x86-64 Linux shell evidence; draft. |
| P1 platform work | [#287 / `383b570d`](https://github.com/Garyu-tt/exoboot/pull/287) | Userspace, native GPU components, standard guest inputs and controls; draft. |
| S31 continuation | [#290 / `59c53051`](https://github.com/Garyu-tt/exoboot/pull/290) | Physical stock Ubuntu `/init`, ISA blocker and preserved COW evidence; draft. |
| Presenter follow-up | [#291 / `ac6808d8`](https://github.com/Garyu-tt/exoboot/pull/291) | Separate corrected frame classification and rebuilt runtime; physical qualification pending. |

The repository had **no GitHub Releases** at this snapshot. The
[Releases page](https://github.com/Garyu-tt/exoboot/releases),
[open PRs](https://github.com/Garyu-tt/exoboot/pulls) and
[Actions](https://github.com/Garyu-tt/exoboot/actions) expose later changes.

## Physical milestones

### A/B update and confirmation

[R104](../exoboot-nyx-ab-physical-r104.md) records an actual update from slot B to
slot A on Hoag, USB re-enumeration, journal sequence 6, running/confirmed A,
matching image hashes and retained slot B. No forced boot failure or physical
automatic rollback test was performed by that experiment.

The [journal](../exoboot-nyx-ab-journal-r108.md) distinguishes corrupt records from
uncertain I/O and checks transitions against the observed journal. It does not
promise immunity to arbitrary filesystem corruption. The
[watchdog contract](../exoboot-nyx-ab-watchdog-r110.md) and later hardware-provider
work require independent qualification of ownership, reset and recovery.

### S27: interactive x86-64 shell on Switch Lite

The physical path was **Exoboot configuration → ARM64 L4T RAM host → native
AArch64 Skrillex runtime → x86-64 Linux guest**. S27 used the pinned diagnostic
kernel `6.12.117-skrillex-p0`; it was not an unchanged distribution kernel.
The `/init` script ran, the guest accepted a fresh challenge, `uname -m` returned
`x86_64`, and a matching response was independently checked in the framebuffer.

Sources: [handoff](https://github.com/Garyu-tt/exoboot/blob/711f21f972383b73df945f0c9f72648e64b15332/docs/P0-PHYSICAL-SHELL-20261218-HANDOFF.md),
[raw serial](https://github.com/Garyu-tt/exoboot/blob/711f21f972383b73df945f0c9f72648e64b15332/docs/evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-27.serial),
[pixel review](https://github.com/Garyu-tt/exoboot/blob/711f21f972383b73df945f0c9f72648e64b15332/docs/evidence/p0-physical-linux-20261217/first-physical/fb27-independent-pixels-review.json).

### S28 / S29: userspace and storage

[P1 #287](https://github.com/Garyu-tt/exoboot/pull/287) records dynamic ELF and
userspace operations for S28, and an unchanged Alpine 3.25.1 dynamic BusyBox
shell, APK database operations and a standard VirtIO-blk/ext4 persistence
challenge for S29. Both remain bounded experiments; S29 used the diagnostic
kernel. Neither is the final Ubuntu desktop target.

### S31: original Ubuntu kernel reached `/init`

The original Ubuntu kernel reached `/init` on physical Switch Lite. Both kernel
W+X checks passed. Original glibc then reported **CPU ISA level is lower than
required**; init exited and the kernel panicked. No guest library or ISA gate was
patched to turn this into a success. The session was subsequently stopped by an
identity-checked external SIGTERM; status 143 is that stop, not a natural
interpreter exit. There was no final runtime-statistics record.

The latest periodic sample was 3,228,682,856 instructions, not an exact final or
panic instruction count. The only presenter event was a resource-zero cleanup
clear, **not a guest frame**. KDE, guest composition and guest GPU acceleration
remain unqualified.

Sources: [continuation](https://github.com/Garyu-tt/exoboot/blob/59c530516ad567b4f9e3d3287c8bc563ea9e68d1/docs/P1-CONTINUATION-20261218.md),
[final evidence and verifier](https://github.com/Garyu-tt/exoboot/tree/59c530516ad567b4f9e3d3287c8bc563ea9e68d1/docs/evidence/p1-stock-compressed-s31-20261218/final-01),
[active queue](https://github.com/Garyu-tt/exoboot/blob/59c530516ad567b4f9e3d3287c8bc563ea9e68d1/docs/P1-TASK-QUEUE.md).

## What the graphics and network controls establish

| Result | Established | Not established |
| --- | --- | --- |
| Native NVIDIA/VirGL controls in #287 | Native shader execution, capsets/fences and checked pixels; standard VirtIO-GPU transport harness. | A guest kernel/Mesa executing through the transport harness. |
| Native production presenter in #287 | 16 checked frames, GPU composition/submission, orientation/crop/cursor/reset controls. | Optical panel acceptance, a guest desktop or performance of a full guest workload. |
| Stock Ubuntu Plasma in QEMU | Original distribution packages run a visible desktop under that control. | Skrillex/Switch execution; GPU acceleration. KWin reported llvmpipe software rendering. |
| Native WLAN/WPA | Original driver/firmware and `wpa_supplicant` control response. | Association, DHCP or physical guest Internet access. The recorded state remained disconnected. |
| Hosted Skrillex guest networking | DHCP and DNS in the recorded Alpine experiments. | Completed HTTPS/package download acceptance. |
| Corrected presenter counters in #291 | Separate resource/cursor/clear classification and a complete rebuilt runtime with component checks. | A new physical Switch run; S31 used the previous frozen runtime. |

Sources: [P1 platform report](https://github.com/Garyu-tt/exoboot/pull/287),
[S31 report](https://github.com/Garyu-tt/exoboot/pull/290),
[presenter follow-up](https://github.com/Garyu-tt/exoboot/pull/291).

## Interface and build evidence

[Companion #277](https://github.com/Garyu-tt/exoboot/pull/277) records two clean
byte-identical native builds and six actual Windows test-suite executions using
synthetic inputs. Its GUI captures are from the actual application, in offline
mode at 120 DPI. Live console USB/IPMI, a running-OS Zephyr adapter and a complete
DPI/controller matrix were outside that pass.

[Visual R03 #280](https://github.com/Garyu-tt/exoboot/pull/280) records real
Chromium checks through a synthetic loopback gateway. Its native Connect
short-window checks passed; the final tray and Companion resize cases remained
not run because of pre-existing held input. The public images retain the scope
of the exact build that produced them.

[B130 #283](https://github.com/Garyu-tt/exoboot/pull/283) includes later actual
Windows captures. Its audit labels `home-restored`, `hardware-confirmed`, `slots`
and `shade-on-home-confirmed` as authoritative; exploratory filename labels are
not substituted for their observed content. See
[Media provenance](MEDIA_PROVENANCE.md).

At the inspected default commit, the
[resource-ownership/layout workflow](https://github.com/Garyu-tt/exoboot/actions/runs/49953451879)
and [guest RAM workflow](https://github.com/Garyu-tt/exoboot/actions/runs/49953452244)
completed successfully. These are specific hosted checks, not a claim that every
workflow or physical feature is accepted. This presentation revision changes no
functional boot, hardware, runtime or translator code.
