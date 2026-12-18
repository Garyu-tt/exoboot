# Exoboot documentation

[English](../README.md) · [Русский](../README.ru.md)

Start with the public overview, then choose a source or evidence trail below.
The technical notes are historical development records: an older limitation may
be superseded by a later note, and a newer open PR may not be in `master`.
[Status](public/STATUS.md) names the inspected branches and revisions.

## Project and public presentation

| Read | Purpose |
| --- | --- |
| [Current status and evidence](public/STATUS.md) | Merged baseline, open integration work, tests and physical results. |
| [Roadmap](public/ROADMAP.md) | Next milestones and acceptance criteria. |
| [Credits and acknowledgements](public/CREDITS.md) | Founder, upstream authors, contributors, AI assistance and unresolved attribution. |
| [Third-party notices](public/THIRD_PARTY_NOTICES.md) | License/source mapping, including the original notice inventory. |
| [Media provenance](public/MEDIA_PROVENANCE.md) | Actual captures, synthetic test data, console reference and presentation render. |
| [Editable graphics](assets/) | Project identity and architecture illustrations. |
| [Skrillex](https://github.com/Garyu-tt/skrillex) | Companion translation project. |

## Build, configuration and interface

| Read | Purpose |
| --- | --- |
| [Build entry point](../README.md#build-and-explore) | Default firmware build and device-free browser demo. |
| [Preserved Hekate / Nyx reference](upstream/HEKATE_REFERENCE.md) | Original configuration tables, inherited features and credits; distinct experimental filenames. |
| [Bootlogo format](../README_BOOTLOGO.md) | Existing bootlogo format and configuration. |
| [Nyx resources](../nyx/README_RES.md) | Existing graphical resources. |
| [Local Web gateway](exoboot-meapi-local-r54.md) | Local browser session behavior; follow later notes for extensions. |
| [Companion source/build guide](https://github.com/Garyu-tt/exoboot/blob/aaa0acc8e060c3acb1d8448ba2ee458674650e17/tools/exoboot/companion/README.md) | Native Windows client in its review branch. |
| [Shared interface integration](https://github.com/Garyu-tt/exoboot/pull/283) | B130 integration and newer actual Windows evidence. |
| [ExoUI native components](https://github.com/Garyu-tt/ExoUI/issues/14) | Separate shared-library workstream. |

## Recovery and management

| Read | Purpose |
| --- | --- |
| [A/B physical update](exoboot-nyx-ab-physical-r104.md) | Observed B-to-A update and confirmation on Hoag. |
| [A/B journal](exoboot-nyx-ab-journal-r108.md) | Uncertain I/O, legal state transitions and compare-and-commit. |
| [Trial watchdog contract](exoboot-nyx-ab-watchdog-r110.md) | Required provider/ownership boundaries and qualification limits. |
| [Confirmation retry](exoboot-nyx-ab-confirm-r113.md) | Bounded read recovery and terminal write outcomes. |
| [USB arbitration](exoboot-meapi-usb-r27.md) | Existing gadget ownership; not simultaneous USB multiplexing. |
| [Core and remote source](../exoboot/) | Portable building blocks and management contracts. |
| [Tests](../tests/) and [workflows](../.github/workflows/) | Exact executable checks and build conditions. |

## Linux and guest-platform work

| Read | Purpose |
| --- | --- |
| [S27 physical shell handoff](https://github.com/Garyu-tt/exoboot/blob/711f21f972383b73df945f0c9f72648e64b15332/docs/P0-PHYSICAL-SHELL-20261218-HANDOFF.md) | Physical path, diagnostic kernel, interactive shell and framebuffer. |
| [P1 architecture contract](https://github.com/Garyu-tt/exoboot/blob/383b570d87ad35225b56b9809fd72fb9a4130d69/docs/P1-ARCHITECTURE-CONTRACT.md) | Original guest OS and standard interfaces. |
| [P1 native/userspace controls](https://github.com/Garyu-tt/exoboot/pull/287) | Userspace, graphics and networking, with separate acceptance limits. |
| [S31 continuation](https://github.com/Garyu-tt/exoboot/blob/59c530516ad567b4f9e3d3287c8bc563ea9e68d1/docs/P1-CONTINUATION-20261218.md) | Physical stock-Ubuntu `/init`, glibc ISA blocker and evidence. |
| [Active P1 queue](https://github.com/Garyu-tt/exoboot/blob/59c530516ad567b4f9e3d3287c8bc563ea9e68d1/docs/P1-TASK-QUEUE.md) | Coordinated work at the snapshot; inspect live PRs before reserving work. |
| [Virtual-platform backlog](backlog/virtual-platform-storage-remote-bmc-r01.md) | Existing storage/remote-platform direction. |

The public ledger intentionally links immutable evidence for historical claims.
For current development, inspect the [open PRs](https://github.com/Garyu-tt/exoboot/pulls)
and [issues](https://github.com/Garyu-tt/exoboot/issues) before changing an active
workstream. The documentation-only presentation branch does not reserve runtime
or physical-device ownership.

## Presentation kit / Комплект оформления

- [Gallery / Галерея](public/GALLERY.md) — identity, diagrams and attributed captures.
- [GitHub About, Topics and Social Preview](public/GITHUB_PRESENTATION.md) — applied values and verification status / применённые значения и статус проверки.
- [Visual source and reproduction / Исходники и пересборка](../design/public-identity/README.md).

## Ukrainian documentation

[Українська версія README](../README.uk.md) · [English](../README.md) · [Русский](../README.ru.md).
