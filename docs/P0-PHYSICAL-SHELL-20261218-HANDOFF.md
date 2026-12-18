# Physical x86-64 shell checkpoint — 18 December 2026

**Physical sample 27 reaches the guest `/init`, accepts an interactive command,
returns `uname -m` = `x86_64`, and renders the response in the active Switch
framebuffer.** The working combination is native Skrillex source `19f53a8`,
the diagnostic Linux 6.12.117 kernel and the separately reproduced musl BusyBox
initramfs. All earlier physical samples keep their original inputs and results.

## Acceptance evidence

| Criterion | Captured evidence |
|---|---|
| Guest kernel starts | Real Switch native runner and guest UART identify Linux `6.12.117-skrillex-p0`; the launcher verifies the runtime, kernel and image hashes before execution. |
| `/init` executes | The unchanged 586-byte init script prints `Skrillex P0 RAM shell; type commands after the prompt.` and starts the guest shell. The earlier kernel `Run /init` line is preserved separately. |
| Interactive shell | A single nonce command goes through the verified live runner's stdin FIFO; a complete response and a subsequent `skrillex-p0# ` prompt follow. |
| `uname -m` | The fresh response contains standalone `x86_64`, kernel release `6.12.117-skrillex-p0`, arithmetic `346`, and the matching end marker. The command text does not contain those expected output lines. |
| Result on the display | A read-only capture of actual `/dev/fb0` (`tegra_fb`) pixels contains the init banner, nonce, architecture, kernel, arithmetic and prompt. At capture, fb0/state is `0`, active VT is `tty1`, brightness is `150` and bl_power is `0`. No optical photograph was obtained. |
| Reproducible inputs and logs | Exact native/kernel/initramfs payloads, complete runtime source, recipes/configurations, build receipts, raw serial/command evidence and framebuffer bytes are preserved. A fresh independent musl build reproduces BusyBox and the image byte for byte; the prior clean kernel reproduction is retained. |

The saved [raw guest response](evidence/p0-physical-linux-20261217/first-physical/sample-27-response.serial)
is 5,662 bytes, SHA256 `cc22e940e450bf28ae9cb718fec291181a6110d392b3cd065c7bb27732a7cad6`.
Its new response block is:

```text
P0-BEGIN:9614b411172563a1d28168120ea2464b
x86_64
6.12.117-skrillex-p0
P0-ARITH:346
P0-END:9614b411172563a1d28168120ea2464b
skrillex-p0#
```

The [delivery receipt](evidence/p0-physical-linux-20261217/first-physical/sample-27-delivery.json)
records runner PID `1832`, starttime `1631412`, the expected executable hash,
FIFO/serial identities, the unchanged host boot ID, one bounded write and
identity still valid afterward. The 181-byte command computes `17 * 19 + 23`.
The 5,337-byte before/prewrite prefix ends in the actual guest prompt. The
writer's immediate 5,338-byte after snapshot contains only the beginning of
the later output; delivery alone was not counted as acknowledgement.
The unchanged offline observer verifies the later complete anchored response
and new prompt. Its [receipt](evidence/p0-physical-linux-20261217/first-physical/sample27-response-observation.json),
the [live archive](evidence/p0-physical-linux-20261217/first-physical/sample-27-live.tgz)
and [independent review](evidence/p0-physical-linux-20261217/first-physical/sample27-independent-live-review.json)
preserve that distinction. No second guest input was sent.

## Actual hardware and display path

The physical host is Nintendo Switch Lite / Tegra X1+ (`nvidia,vali`), ARM64
Linux `4.9.140-l4t #139`, boot ID
`6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`. Existing Exoboot Companion / MEAPI and
USB ACM COM3 control the preserved Exoboot/L4T RAM-host path. Skrillex's static
AArch64 runner executes the x86-64 guest. Guest COM1 becomes the runner's UART
log; the bounded ARM-host `tail -f` relay sends those unchanged bytes to tty0
and the physical fbcon. The guest kernel itself has no VT/framebuffer driver.

![Captured physical Switch framebuffer](evidence/p0-physical-linux-20261217/first-physical/fb27-shell-landscape.png)

The [framebuffer archive](evidence/p0-physical-linux-20261217/first-physical/fb27-shell.tgz)
is 46,141 bytes, SHA256 `162c8b499677aab66af4fd65d9afec36cd9f5f0dc33dbf91203d95ba304cb25f`.
It preserves 3,686,400 pixel bytes, SHA256
`aa698eb97a2480b029daa8df50045f888da500595d872a2d609e196b4e9b7171`, plus
layout and display-state records. The displayed PNG is an exact BGRA-to-RGB
decode and 270-degree rotation; no text was synthesized, overlaid or cropped.
Its SHA256 is `0a590887e3825106a8eab57442bfb9a60a7a5282e972b68f4e64c6a107306677`.
The capture covers host uptime `16503.353030995`–`16503.367342349`; the later
live-export snapshot at `16624.01` is not the first response time. Two trailing
fbmem ioctl diagnostics originate from the host capture helper. Pixel memory
and active display/backlight readbacks establish rendering on this physical
display path; an independent optical observation is not claimed.

## Exact working inputs

| Component | Bytes / identity | SHA256 or tree |
|---|---|---|
| Runtime source | Local `19f53a8d2926f6ae1d70a9bd503b45d6a2170ce8`; published metadata variant `e1bda71c0515d03f6f1f3f421e4a15189058e3b3` | Identical tree `3503f5a647ef346e73b9ddd15f6d0115e3b50fb0` |
| Static AArch64 runner | 926,936 | `7b60e42f90de5e1383891d59a32bc30f8c9f8ce1da7525da353ad88228f9117d` |
| x86-64 diagnostic kernel | 1,168,384 | `5e43f34f7364836e86267b5510000188c989d9117b08acf325db2f5ac85e7db7` |
| musl shell initramfs | 118,215 | `76702db13b3abcbac341b2cc5998bf0cc092649409f316500b76d45d5128eb08` |
| BusyBox inside image | 214,824 | `993a417caff2c309f7cb5138a992516b2c7d45bcf808e4e00995ef7ffc49d333` |
| Exact launcher | 1,555 | `5b53dcda4b1bd1bb92f22520e5539c217649cc6012b4cf57c8ca7da587c72043` |
| Clean musl recipe | 13,357 | `34500dc67f79caa52dd6afbf626108c1acf8bd37ab37880f45b2ca730723a4be` |

Native runtime build and transfer receipts are the existing `pcmpeqb26-*`
records: the same hash-verified RAM executable is reused for S27. The image
alone changes from the original glibc BusyBox input. `/init`, its applet links
and generator are unchanged; independent review found only the BusyBox cpio
payload different. `uname` retains the upstream guest syscall path.

The [reproduction guide](evidence/p0-musl-shell-20261218/MUSL_REPRODUCTION.md),
[exact recipe](../tools/p0/build-minimal-musl-shell.py), full 23-file build-log
archive and independent review record nine successful clean-build steps in
52.159 seconds and seven identical output/configuration/library identities.
The native binary and full source are preserved with compiler/libc hashes and
actual build command; this checkpoint does not claim an independent second
AArch64 build or byte identity across different toolchains.

## Preserved bundle and bounded completion

The complete [physical27-boot-bundle.tar.gz](evidence/p0-physical-linux-20261217/first-physical/physical27-boot-bundle.tar.gz)
is retained in Git: 3,196,330 bytes, SHA256
`5a2b8d07659cde1343fe5a417397d5fd90c48b3c8db702dcbf18337748568eb1`.
It contains 39 files, including all three exact boot payloads, the full runtime
source snapshot and the original launcher. The
[manifest](evidence/p0-physical-linux-20261217/first-physical/physical27-boot-bundle-manifest.json)
and [final review](evidence/p0-physical-linux-20261217/first-physical/physical27-boot-bundle-independent-review.json)
verify every file. Its raw packaging records predate final approval and retain
that historical pending label; the separate final review approves the unchanged
archive. Pinned toolchains and external kernel/musl/BusyBox source archives are
recorded build dependencies, not bundled installers.

After acceptance, the original timeout ended S27 with raw status 143 at uptime
16914.16, from start 16314.12: 600.04 seconds. The
[final archive](evidence/p0-physical-linux-20261217/first-physical/sample-27.tgz)
is 71,550 bytes, SHA256 `461308e674527e4045c2140e26a28a76d2e0e8e0bff156072bde88535aee1bbc`.
The final UART is 5,686 bytes, SHA256
`d3bf58927f45110dbd9eb9b8a30588b3da2a9575cf1dec0d11b0d74b45321fd7`;
it is exactly the accepted response plus `random: crng init done\r\n`.
The full 899,595-byte cumulative capture extends both S26 and the live snapshot
unchanged. Last printed progress is 264,112,079 retirements / 158,245 calls and
97,520,000 native syncs, not exact final totals. No unsupported/page-fault stop
or further input occurred. The bounded guest and display relay have ended;
the same RAM host and active display state are observed after termination.
See the [final verification](evidence/p0-physical-linux-20261217/first-physical/sample27-final-verification.json)
and [independent final review](evidence/p0-physical-linux-20261217/first-physical/sample27-final-independent-review.json).

## Reproduce from the preserved RAM-host path

Use the frozen [launch27.sh](evidence/p0-physical-linux-20261217/first-physical/launch27.sh)
and boot-bundle guide as the command/identity reference. Prepared host paths are
`/run/p0/ld16-pcm2695a3`, `/run/p0/bzImage-minimal612` and
`/run/p0/initrd-musl95a3.gz`, with host BusyBox at `/p0/busybox`.
The run uses native mode, profile16, 1,536 MiB guest RAM, no guest disks,
3,200,000,000 retired-instruction budget, 440,000-call bound and `--serial-stdin`.
The external TERM deadline is 600 seconds with five-second KILL grace.

```text
console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable
```

The launcher verifies all three hashes, creates a fresh sample directory/FIFO,
keeps stdin open and records PID, command, UART, runner diagnostics and final
status. Preserve the existing sample-27 directory: the historical launcher
intentionally refuses an existing directory. Any later repeat needs a new
sample name in a separate reviewed copy. Root remains the sole physical-device
operator; use the existing Companion/MEAPI transport and bounded, hash-verified
RAM transfers. A shell marker, transport ACK or successful FIFO write alone
does not replace the complete guest response check.

This checkpoint does not update the firmware, SD boot configuration or pending
v2 RAM-host image. Working slot A, common IPL and the established rollback path
are left unchanged; no new post-launch protected-SD hash readback is asserted.
Existing uncommitted source work and other agents' build directories remain
intact. The successful guest is a bounded RAM session, not a persistent rootfs
installation or admission of the independent direct bare-metal receiver.

## Continuation boundaries

Preserve the accepted build and evidence before further work. The original
Ubuntu-kernel compatibility target remains incomplete. Source `796464f`
(published `4bc036c8`, tree `d873f62d`) is a separate newer original-initramfs
candidate: its hosted reference stops at a guest page fault, RIP `0x4e18ce`,
linear `0x7ffe16955758`. It was not the S27 runtime. Its trace is retained for
future investigation; there is no need to redo it to establish this shell result.

The [full physical history](P0-PHYSICAL-LINUX-20261217.md) and
[canonical observation](evidence/p0-physical-linux-20261217/first-physical/physical-observation.json)
retain all earlier failures, snapshots and exact source/publication mappings.
The separate hosted musl nonce uses a different value and has its own final
GNU-timeout124 record; it is not substituted for the physical proof above.
Future JIT/AOT/PGO, persistent caches, performance comparisons and OS switching
remain later stages of development.
