# Armada on Switch and the Exoboot display path

**Retain the working NVIDIA EGLStream path on Lite.** Add separate render
and display capability checks to a candidate DRM backend. A Linux-NX port
requires a different graphics integration and board testing. It does not
resolve the current image distortion by itself.

## Pinned review

* [Armada PR 1060](https://github.com/armada-os/armada/pull/1060) was open
  with [ETCHDEV head 8c71a6a5](https://github.com/ETCHDEV/armada/commit/8c71a6a5cefb5712406d1298152187daef892104)
  at review. Git root tree `0fba1b4f9ab798893d4054a64e58d04531d3e575`,
  [Switch subtree](https://github.com/ETCHDEV/armada/tree/8c71a6a5cefb5712406d1298152187daef892104/devices/nintendo-switch)
  `0fc2e8b3614c6f34073f659638931b8dc7a9fdea`. Its
  [overview](https://github.com/ETCHDEV/armada/blob/8c71a6a5cefb5712406d1298152187daef892104/devices/nintendo-switch/HOW-IT-WORKS.md)
  and [reported limitations](https://github.com/ETCHDEV/armada/blob/8c71a6a5cefb5712406d1298152187daef892104/devices/nintendo-switch/KNOWN-ISSUES.md)
  distinguish OLED observations from V1, V2 and Lite expectations.
* GitLab refs/heads/nx/v7.4 resolved on 2026-12-20 to
  [07e0c419b9f53fd74c82cf918dab939e45484f73](https://gitlab.com/l4t-community/kernel/linux-nx/-/commit/07e0c419b9f53fd74c82cf918dab939e45484f73).
  This matches the overridable default prefix in the kernel build script.
  The remote ref does not establish a binary's build provenance.
* [Mesa inventory](MESA.md) covers 64 Switch patches on top of 29 shared
  patches. [Kernel and peripherals](KERNEL.md) covers 21 kernel patches,
  board variants, DDR200, controllers and power. [CPU and memory](A57-MEMORY.md)
  covers A57 instruction selection, guest ordering, host pressure and I/O.
  [Physical memory](G08-MEMORY.md) separates the measurable mapping classes.
* Review references for [Exoboot](https://github.com/Garyu-tt/exoboot/tree/850cb09ed9765fc3c61d7fb6be9cba6cc1b7cd36)
  and [Skrillex](https://github.com/Garyu-tt/skrillex/tree/612cc924d2c54d9b46a53ff565e9d500311479ae)
  include newer evidence. The running Native16 translator derives from
  Skrillex 19768100914f53e569cf37faef57a68dd1af2186.

## What changes on a split device

[ETCHDEV's Gamescope 9001](https://github.com/ETCHDEV/armada/blob/8c71a6a5cefb5712406d1298152187daef892104/devices/nintendo-switch/packages/gamescope/patches/9001-drm-use-a-kms-device-when-the-vulkan-device-has-none.patch)
changes init_drm. If the currently selected Vulkan device has no KMS,
Gamescope closes its session KMS handle, asks the session to choose a
device, checks KMS again and refreshes the primary name. It still needs
atomic capability. Device discovery alone cannot validate a shared buffer.
Patch blob `8a53d2aaa91227e20638728a3c8444ee7110cf75`, SHA-256
`a41b0f6ea7c4163382d1ee6d48f0a0cd489551493133ff27dbe63aa4ef98fb3c`.
The Switch build stages the patch via build-packages.sh lines 24–35.
The common gamescope/build.sh enumerates numbered patches in version
order. We inspected sources only.

The corresponding evidence on our [physical Lite](../p1-g08-native16-physical-20261220/G08-CLIENT-1837.md)
already includes matched producer and consumer counters, a physical
checker pattern and a successful guest client. These narrow the question
to what each stage actually displayed.

| Layer | Native16 | Consequence |
| --- | --- | --- |
| Guest | Stock AMD64 Ubuntu modesetting, Virtual-1, VirtIO GPU, DRI2 and GLX | Keep the x86-64 ABI, Mesa, kernel and guest resolution unchanged. |
| Renderer | VirGL borrows the NVIDIA EGL display, selects GL and presents exported texture objects | This path has no Vulkan-to-KMS selection step. Measure backing copies and fence waits separately from texture import. |
| Producer | [Exoboot output](../../../tools/p1/native-output-device.c) requests 720×1280 current mode. The local NVIDIA backend checks EGL width and height in nvgldemo_main.c lines 725–732. | Repeating the same surface queries cannot identify the physical plane transform. |
| Display | Local nvgldemo_win_egldevice.c lines 602–626 query the device DRM node, atomic client and universal plane capabilities, resources and planes. Lines 908–915 and 1015–1021 handle current mode and plane setup. | Imported EGLImage, stream consumption, fb0 and the actual scanned-out plane are separate observations. Retain the active owner. |
| Panel | tegradc reports 720×1280 at 60 Hz. The second photograph shows a near-central region about 114×36. | A transformed cursor allocation is plausible. Require paired asymmetric content before any compensation. |

For a future split backend bind the render identity separately from a
session-provided display device. Require the active connector, CRTC,
plane, source and destination rectangles and rotation properties. Match
the exact format, modifier and per-plane strides and offsets from the
export. Validate import, synchronization and an atomic test of the same
state. Decline ambiguous or stale choices. Retain buffer ownership until
both rendering and display have finished. The [Linux KMS interface](https://docs.kernel.org/gpu/drm-kms.html)
and [DMA-BUF synchronization model](https://docs.kernel.org/driver-api/dma-buf.html)
are the reference points. Keep a working EGLStream binding intact.

## Port decision and qualification

No migration branch is warranted at this cut. A Linux-NX hardware trial
first needs an independent boot path and a known-good renderer, memory
budget and panel configuration for Vali. A viable branch would keep the
host boundary at the existing VirtIO device, with a different sink for
GBM, dma-buf and atomic KMS. Preserve USIR, x86 ordering, single-vCPU
serialization and the unmodified guest throughout. Avoid mixed L4T and
Nouveau firmware stacks. Suspend, external video, OLED DDR200 and
unverified graphics tuning stay outside the Lite baseline.

For storage, compare equal read-only datasets and equal free-memory and
power conditions per board and card. Record negotiated mode and retries,
cold and warm sequential MiB/s, random 4 KiB QD1 IOPS and p50/p95/p99
latency, root-to-login time, application launch to first update, missed
frame deadlines and input response under I/O. Alternate control and
candidate order. Reject read errors, corruption or responsiveness
regressions. G08 reads a compressed RAM-resident base. None of its rates
measures SD speed.

## Implementation and limits

The [C11 output route selector](route/README.md) implements explicit
separation of render and display identities with a conservative fallback.
It checks exact format and modifier support, the import and framebuffer,
synchronization, output ownership and a prior test-only atomic validation.
The active EGLStream route stays in place. There were 313 passing checks
per run with GCC, Clang, sanitizer instrumentation and an AArch64 cross-build
under QEMU Cortex-A57. This is a standalone candidate. No DRM adapter was
linked and no live modeset was performed.

The [optional swap timing patch](timing/README.md) brackets host presentation
stages. Six offline parser tests and 13 clock cases passed, the latter with
both GCC and Clang. A clean copy of the G08 presenter was built twice with
the original headers for Cortex-A57. The untimed object matched G08 exactly.
Enabling timing changed the object. Macro values 0 and 2 failed compilation.
The instrumented result has not run on the console. Swap intervals alone
cannot measure application frame rate, scanout or touch-to-photon latency.

| ARM64 artifact | SHA-256 |
| --- | --- |
| Patch | `f9b238e824fb232095d56da7feff488b5c2a13f7cf4781a2e10fa052c9309b30` |
| Patched C source | `3ad4483ac3babbd71c2396d80fcc1c4023d8b61616c5fd5dd47ac0b02114c486` |
| Default object | `a9bf700d5a237f3fd78aa44ee149b83f8446f7a7a582623b38a5625a790cf662` |
| Timed object | `2af028672a72433e7170560bf3000c1c049face4aa5c2d99f86d486ec7d14516` |

## Physical status after G08

[Terminal evidence](../p1-g08-native16-physical-20261220/G08-CLOSED-1849.md)
and [memory observations](G08-MEMORY.md) describe this run. The stopping
instruction is [in the guest X11 cursor path](https://github.com/Garyu-tt/skrillex/tree/c84b347c01184a3dbbba8d80ca5927938fd53df8/docs/evidence/p1-native17-xcursor-20261220).
A missing host KMS device does not explain an unsupported guest opcode.

| Gate | Direct evidence and remaining work |
| --- | --- |
| A. Framebuffer | Repeated resource swaps, cursor and root pattern on Lite. Geometry and long-term stability still require a paired capture and photo. |
| B. DRM/KMS | Guest virtio_gpu and modesetting selected Virtual-1 at 1280×720. The NVIDIA host path presented. The actual host plane transform and a separate GBM/atomic route remain unmeasured. |
| C. Client window | xdpyinfo returned 0. No attributable xmessage frame before termination. |
| D. Server | Xorg signalled ready and answered the authenticated client. This individual milestone precedes a verified window. |
| E. Desktop | Stock KWin Wayland and Plasma session have no verified start. |
| F. Hardware 3D | Seven GPU contexts and zero host rejections. Need an accelerated guest renderer, successful guest submissions and matched output over the same interval. |
| G. Measurements | 494 memory samples and 14,808 seconds of diagnostic lifetime. Frame latency, guest FPS and desktop stability remain open. |

## Provenance

No Armada executable, binary firmware, third-party patch text or vendor
source is redistributed here. The design comparison credits ETCHDEV,
Armada contributors, Switchroot and mojyack. Consult the pinned
[license index](https://github.com/ETCHDEV/armada/blob/8c71a6a5cefb5712406d1298152187daef892104/LICENSE.md)
and [device notice](https://github.com/ETCHDEV/armada/blob/8c71a6a5cefb5712406d1298152187daef892104/devices/nintendo-switch/NOTICE.md).
For any future direct import preserve the upstream commit, authors,
license text, original patch digest, applied order and local delta.
Firmware needs a separate redistribution decision. The independent
checks in this directory require no Armada program execution.
