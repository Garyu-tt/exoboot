[**English**](README.md) · [Русский](README.ru.md) · [Українська](README.uk.md)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/brand/exoboot-banner-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/brand/exoboot-banner-light.svg">
  <img alt="Exoboot — the original double-chevron mark" src="docs/assets/brand/exoboot-banner-light.svg" width="100%">
</picture>

[![Stage: experimental](https://img.shields.io/badge/stage-experimental-66519A?style=flat-square)](docs/public/STATUS.md)
[![Platform: Nintendo Switch](https://img.shields.io/badge/platform-Nintendo%20Switch-14678D?style=flat-square)](#devices)
[![License: GPL-2.0](https://img.shields.io/badge/license-GPL--2.0-485E76?style=flat-square)](LICENSE)

**A Nintendo Switch bootloader and a foundation for exploring other operating systems.**

[Documentation](docs/README.md) · [Current status](docs/public/STATUS.md) · [Roadmap](docs/public/ROADMAP.md) · [Releases](https://github.com/Garyu-tt/exoboot/releases) · [Skrillex](https://github.com/Garyu-tt/skrillex)

## Why I am building Exoboot

I want the Switch to be a machine I can understand, recover and put to new uses.
Exoboot brings boot management, diagnostics and the tools around the device into
one coherent project. Its longer-term role is to provide the platform on which
other operating systems can run, including x86-64 guests through Skrillex.

I am **Mirbi (Garyu-tt)**, the founder and author of the project's concept and
architectural direction. Exoboot builds on **Hekate and Nyx**; that foundation,
its authors and its existing capabilities are part of the project's identity.
My design principle is to extend that work while keeping a usable recovery path.
The upstream code is credited throughout the sources and in [Credits](docs/public/CREDITS.md).

For the surrounding tools, the rule is simple: **one function, one implementation,
multiple views**. Console, desktop and browser interfaces should share contracts
and presentation resources, with each operation owned by the appropriate service.
See the [shared-interface integration](https://github.com/Garyu-tt/exoboot/pull/283).

## Development Philosophy

I develop Exoboot with active use of large language models and autonomous AI
agents. I define the concept, architectural direction, requirements and quality
criteria; the agents help implement, research, optimize, debug and test the
system. Several independent agents participate so that a proposed change and its
verification can be examined from different perspectives.

This is a deliberate engineering method. I invest substantial personal funds,
compute and time in it, and keep the origin of the work visible in commits,
review records and attribution. Experiments, automated tests and trials on real
hardware turn an idea into evidence. Each result keeps the limits of the test
that actually produced it.

I judge the work by correctness, reproducibility and a functioning system. A
change earns trust through review, repeatable checks and observed behavior;
[the evidence ledger](docs/public/STATUS.md) shows what has been demonstrated and
what still needs work.

## Where the project stands

**Development snapshot: 18 December 2026.** The default branch and the active
integration branches are different. The public `master` baseline is
[`fbf9cde4`](https://github.com/Garyu-tt/exoboot/commit/fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781);
the newer UI, Companion and Linux work linked below is under review in separate PRs.
There is no packaged Exoboot release on the Releases page at this snapshot.

| Area | Evidence and present boundary |
| --- | --- |
| Boot and recovery | Hekate/Nyx-derived boot paths and tools; an actual A/B update and confirmation on Switch Lite are [recorded](docs/exoboot-nyx-ab-physical-r104.md). Forced-failure automatic rollback is not established by that test. |
| Shared interface and Companion | Native builds, Windows execution and interface evidence are published in [#277](https://github.com/Garyu-tt/exoboot/pull/277), [#280](https://github.com/Garyu-tt/exoboot/pull/280) and [#283](https://github.com/Garyu-tt/exoboot/pull/283). These are integration branches. |
| Physical x86-64 Linux | S27 reached `/init` and an interactive shell on a real Switch Lite using a diagnostic kernel, with a fresh challenge and matching framebuffer evidence. [#284](https://github.com/Garyu-tt/exoboot/pull/284) |
| Original distribution kernel | Physical S31 reached `/init` with the original Ubuntu kernel; glibc rejected the exposed CPU ISA level, then init exited and the kernel panicked. [#290](https://github.com/Garyu-tt/exoboot/pull/290) |
| KDE and guest GPU acceleration | Development targets. Native GPU component tests and a QEMU desktop control exist; neither establishes accelerated KDE through Skrillex on Switch. [#287](https://github.com/Garyu-tt/exoboot/pull/287) |

[The evidence ledger](docs/public/STATUS.md) separates merged code, integration
work, host tests and physical results. Passing CI alone is not device acceptance.

## The interface

The direction is a compact, legible system interface: five main sections,
shared vector artwork, a hierarchy column and a working area. Home uses a wider
dashboard. The console keeps access to the existing boot and diagnostic tools;
Companion presents the same project from the desktop.

### Exoboot Companion on Windows

![Exoboot Companion, actual Windows application in offline mode](docs/assets/screenshots/companion-home.png)

![Exoboot Companion, actual Windows light-theme settings](docs/assets/screenshots/companion-settings-light.png)

These are captures of the native application. The Home and light-theme images
come from individually identified review builds; the screens are in **offline
mode**, with unavailable device readings left unavailable. See
[capture provenance](docs/public/MEDIA_PROVENANCE.md) and the
[Windows review](https://github.com/Garyu-tt/exoboot/blob/aaa0acc8e060c3acb1d8448ba2ee458674650e17/tools/exoboot/companion/review/windows-r02/COMPANION_WINDOWS_QA.md).

### Exoboot Web

![Actual Exoboot Web interface in Chromium, using a synthetic gateway](docs/assets/screenshots/exoboot-web-telemetry.png)

A capture of the real browser frontend with a **synthetic gateway**. The displayed
values are test data. This does not establish a physical console connection.
[Web review and source](https://github.com/Garyu-tt/exoboot/pull/280).

<details>
<summary>Console presentation render and physical Linux evidence</summary>

![Nintendo Switch presentation with an Exoboot console design reference](docs/assets/brand/exoboot-device.svg)

A presentation composition using the documented console design reference.
**This is not a console screenshot or a photograph.** A verified current capture
of the console GUI was not available for this edition.

![Actual physical Switch Lite framebuffer from the S27 Linux shell experiment](docs/assets/screenshots/switch-linux-s27.png)

S27 captures the physical framebuffer with the diagnostic guest UART mirrored
onto the ARM64 host console. It shows the experimental shell, not guest GPU
output or the Exoboot GUI. [Evidence](https://github.com/Garyu-tt/exoboot/pull/284) ·
[Media provenance](docs/public/MEDIA_PROVENANCE.md).

</details>

## Architecture

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/brand/exoboot-architecture-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/brand/exoboot-architecture-light.svg">
  <img alt="Exoboot architecture: boot and recovery foundation, platform services, console and remote views, and experimental Skrillex integration" src="docs/assets/brand/exoboot-architecture-light.svg" width="100%">
</picture>

| Component | Responsibility and source |
| --- | --- |
| IPL and platform foundation | Early initialization, configuration and boot selection in [`bootloader/`](bootloader/); hardware drivers and services in [`bdk/`](bdk/). |
| Nyx / Exoboot UI | Console interface and access to inherited tools in [`nyx/`](nyx/). The newer shared interface is tracked in [#276](https://github.com/Garyu-tt/exoboot/pull/276) and [#283](https://github.com/Garyu-tt/exoboot/pull/283). |
| Portable Exoboot contracts | Image, storage, guest memory, EFI, recovery and management building blocks in [`exoboot/`](exoboot/), with host regressions in [`tests/`](tests/). Individual contracts do not imply a complete general-purpose PC platform. |
| MEAPI and host tools | Explicit device-management and remote-view contracts in [`exoboot/remote/`](exoboot/remote/) and [`tools/exoboot/`](tools/exoboot/); capability and ownership checks stay with the services. |
| Skrillex | Experimental cross-architecture execution. The actual S27 path uses an ARM64 L4T RAM host launched through the preserved Exoboot configuration. It is not a direct bare-metal guest handoff. |

### Companion, Zephyr and ExoUI

**Exoboot Companion** is the Windows x64 client developed in C++20 with Win32,
Direct2D and DirectWrite. WebView2 hosts the existing IPMI view. Its integration
branch includes protocol, package, telemetry, settings, guest/offline controls
and an update acknowledgement tied to the selected archive and session.
The embedded IPMI view needs the Microsoft WebView2 Runtime. Native offline
tests are documented separately from physical USB and live-device acceptance.
[Source and build guide](https://github.com/Garyu-tt/exoboot/blob/aaa0acc8e060c3acb1d8448ba2ee458674650e17/tools/exoboot/companion/README.md).

**Zephyr** is the project's modular interface direction. The reviewed UI stack
contains a quick-settings drawer; the separate running-OS overlay has host
contracts and test fixtures. A working overlay in every guest OS is not claimed.
Its boundaries and existing-provider integration are described in
[#244](https://github.com/Garyu-tt/exoboot/pull/244) and
[#276](https://github.com/Garyu-tt/exoboot/pull/276).

**[ExoUI](https://github.com/Garyu-tt/ExoUI)** develops shared native visual
components, vectors, themes and input behavior for the ecosystem. Its
[native-component workstream](https://github.com/Garyu-tt/ExoUI/issues/14) is in
progress. The current Exoboot shared-interface implementation and the separate
ExoUI library must not be mistaken for a completed migration of every frontend.

## Recovery and A/B slots

Experimental work needs a way back. Exoboot separates its Nyx and update
filenames from the stock Hekate files, and adds a journaled two-slot update path.
The journal records the confirmed slot, trial slot and attempts; staging targets
the inactive slot and verification precedes activation.

The implementation includes duplicate journal records, image hashes,
compare-and-commit transitions and explicit uncertainty handling. A physical
B-to-A update and confirmation was recorded on Hoag (Switch Lite), with the
other slot retained. Independent watchdog recovery, reset ownership and
power-loss behavior require their own qualification.
[Journal](docs/exoboot-nyx-ab-journal-r108.md) ·
[Physical update](docs/exoboot-nyx-ab-physical-r104.md) ·
[Watchdog contract](docs/exoboot-nyx-ab-watchdog-r110.md).

## Devices

| Device family | Scope |
| --- | --- |
| Original Switch / Erista (T210) | Inherited Hekate/BDK board paths. New Exoboot experiments need their own device evidence. |
| Revised Switch, Switch Lite and OLED / Mariko (T210B01) | Inherited board support; the physical Linux and A/B results cited here are specifically from **Switch Lite / Hoag**. |
| Windows x64 | Companion client; native execution is documented for the review builds above. |

Payload entry still depends on the device's existing boot setup. This project
does not make an otherwise unsupported console boot arbitrary payloads.
See the [board detection](bdk/soc/fuse.c), [hardware definitions](bdk/soc/hw_init.h)
and [preserved Hekate reference](docs/upstream/HEKATE_REFERENCE.md).

## Exoboot × Skrillex

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/brand/ecosystem-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="docs/assets/brand/ecosystem-light.svg">
  <img alt="Exoboot prepares the platform; Skrillex executes x86-64 guest code on ARM64; standard guest interfaces connect to native backends" src="docs/assets/brand/ecosystem-light.svg" width="100%">
</picture>

Exoboot owns the platform-facing integration; Skrillex owns instruction
semantics and cross-architecture execution. The current physical work uses an
ARM64 host and standard virtual-device interfaces. The goal is to boot an
unchanged distribution: its original kernel, libc, systemd, Mesa, KDE and
applications. CPU or virtual-device failures belong in the translation or
platform layer. Reduced diagnostic images remain useful experiments, with their
limits stated explicitly. [P1 contract and evidence](https://github.com/Garyu-tt/exoboot/pull/287).

## Build and explore

Start from an isolated checkout. The default firmware build uses **devkitARM**
and GNU Make; `DEVKITARM` must point to an existing installation containing
`base_rules`, as required by the [Makefile](Makefile).

```sh
git clone https://github.com/Garyu-tt/exoboot.git
cd exoboot
export DEVKITARM=/opt/devkitpro/devkitARM
make -j2
```

The default build creates `output/hekate.bin` and the matching Nyx/module outputs.
For experimental profiles, use the exact branch's guide and pinned build inputs;
do not mix artifacts from unrelated revisions. A successful build alone does
not qualify a physical-device update. The
[workflow directory](.github/workflows/) records reproducible checks and profile gates.

For a device-free look at the existing browser observer:

```sh
python3 tools/exoboot/meapi_http.py --demo --port 8765
```

Open the loopback address printed by the tool. This is a **synthetic demo**,
not a connection to a Switch. See the [local gateway guide](docs/exoboot-meapi-local-r54.md).
Companion lives in the linked review branch, so follow its own build guide above.

Hardware trial instructions, original configuration tables and the distinct
Exoboot filenames are preserved in the [Hekate / Nyx reference](docs/upstream/HEKATE_REFERENCE.md).
Keep the known-working slot and common IPL available when evaluating a candidate.

## What comes next

The immediate work is to complete the guest CPU baseline, advance the unchanged
Linux boot, connect and qualify standard display/input/network paths, then
reach a physical KDE session with measured GPU acceleration. UI refinement and
ExoUI integration proceed as separate, reviewable workstreams.
Longer term, **Exodus** is the direction for a broader guest platform, beyond
the present Switch/Linux experiments. These are milestones, not release dates.
[Roadmap and acceptance criteria](docs/public/ROADMAP.md).

## Credits and acknowledgements

**Mirbi (Garyu-tt)** founded Exoboot and defines its concept and architectural
direction. **Hekate** credits naehrwert, st4rk and CTCaer; **Nyx GUI** credits
CTCaer. Their work, and the contributions of upstream authors, remain attributed
in the code and the [preserved reference](docs/upstream/HEKATE_REFERENCE.md).

The requested credit for **Никс (Nix)** is tracked in [Credits](docs/public/CREDITS.md#nix--никс):
the inspected history does not yet establish a matching identity or a specific
authored material. It is kept separate from **Nyx**, the upstream interface.
AI-assisted implementation, research and tests are acknowledged with their
recorded identities and evidence, without transferring upstream authorship.

[Credits](docs/public/CREDITS.md) · [Acknowledgements](docs/public/CREDITS.md#acknowledgements) · [Third-party notices](docs/public/THIRD_PARTY_NOTICES.md) · [License](LICENSE)

Exoboot retains the repository's GPL-2.0 license and all component-specific
notices. Nintendo Switch is a Nintendo trademark; this independent project is
not affiliated with Nintendo. The SVG/PNG assets live in
[`docs/assets/`](docs/assets/); editable generators, fonts and the original UI
reference live in [`design/public-identity/`](design/public-identity/) and
[`design/public-media/`](design/public-media/).
[Media provenance](docs/public/MEDIA_PROVENANCE.md) identifies every capture.

[Ecosystem catalog](https://github.com/Garyu-tt/Garyu-tt) · [ExoUI](https://github.com/Garyu-tt/ExoUI) · [EmergMesh](https://github.com/Garyu-tt/EmergMesh) · [Noosphere](https://github.com/Garyu-tt/noosphere-lite-mcp)
