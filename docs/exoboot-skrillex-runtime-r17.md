# Skrillex runtime integration audit R17 (#7, #9)
Inspected Garyu-tt/skrillex branch codex/linux-system-next:
- include/skrillex/machine.h: checked physical RAM/MMIO map, max 32
  regions, MMIO callbacks use relative offsets and return nonzero for
  success; rejected callbacks must not mutate device state or read output.
- include/skrillex/x64_pci_config.h: existing empty CF8/CFC implementation
  is not a populated PCI bus. Disabled/unclaimed cycles return UNMAPPED.
- include/skrillex/x64_lapic.h: fixed edge only, no level-triggered input.
- docs/machine.md: prepared AMD64 system mode with VirtIO-MMIO, page
  tables, IDT and fixed-edge xAPIC; reset/firmware boot and level routing
  still listed as missing. This branch is not the default branch.
- feature/exoboot-handoff-receiver has the separate SKRHAND1 parser;
  source/exoboot_handoff.c was absent on codex/linux-system-next.

## Required integration work
1. Align MMIO relative offset and little-endian byte-buffer conventions
   and status mapping. A device error signaled in port status is a
   successful bus transaction; a rejected transaction cannot mutate state.
   R17 corrects this distinction for unsupported command-slot writes.
2. Map only owned RAM regions and reserve a dedicated PCI BAR; exclude
   MMIO from DMA spans. Freeze guest execution and RAM mappings for each
   synchronous command. Runtime must handle native-code cache invalidation
   after device writes, including DMA caused by port accesses if applicable.
3. Combine PCI config routing with existing devices, respect UNMAPPED
   for unclaimed cycles and define BDF allocation. Do not map an AHCI
   function over VirtIO or local APIC.
4. Implement genuine level-triggered routing and EOI/reassert behavior.
   Do not substitute edge-only LAPIC raise for INTx.
5. Resolve source licensing before direct compilation/linking: Exoboot
   modules are currently marked GPL-2.0-only; Skrillex branch is
   GPL-3.0-or-later. Obtain appropriate permission or use a genuinely
   separate interoperable implementation with compatible licensing.
   No source copied or relicensed in this audit.
6. Join the handoff receiver with the selected system branch and validate
   a synthetic guest through PCI discovery, MMIO, disk/ISO and interrupt.
   Only then attempt firmware/installer boot. No real guest boot claimed.

These observations refer to inspected branch files, not a verified
combined build. No Skrillex source changes in this PR.

## Bare-metal boundary in the later snapshots

- The [Skrillex NRO target](https://github.com/Garyu-tt/skrillex/blob/89ab70ee34c2624208a289e4ae55c2b2769aa26b/Makefile#L411-L434)
  links libnx. Its name is not evidence of a pre-OS executable.
- The [native execution capability](https://github.com/Garyu-tt/skrillex/blob/89ab70ee34c2624208a289e4ae55c2b2769aa26b/source/native_code.c#L45-L53)
  selects libnx JIT on Switch userland or executable mappings on AArch64 Linux.
  With neither environment present it reports unavailable. The [invoke branch](https://github.com/Garyu-tt/skrillex/blob/89ab70ee34c2624208a289e4ae55c2b2769aa26b/source/native_code.c#L140-L161)
  also refuses execution there. A pre-OS runtime needs a separate, reviewed
  platform implementation; the existing targets cannot simply be relabelled.
- The [receiver-only link test](https://github.com/Garyu-tt/skrillex/actions/runs/48900906131)
  succeeded on an AArch64 object using test memory routines. It did not execute
  guest code or link the CPU runtime against a target platform.
- Keep a separate evidence gate for actual resident entry and current
  ownership, including [withdrawal after preflight](https://github.com/Garyu-tt/skrillex/pull/935).
  Without a reviewed platform implementation and authorized target evidence,
  retain the native-only fallback and record resident execution as NOT RUN.

## Heapless host reference (2026-12-12)

- [Skrillex #981](https://github.com/Garyu-tt/skrillex/pull/981) was merged
  into the system branch as [`4e0a643`](https://github.com/Garyu-tt/skrillex/commit/4e0a6433095c8b61d62794ca547cdd760b318a15).
  Its [exact PR run](https://github.com/Garyu-tt/skrillex/actions/runs/48912374140)
  passed the standalone Linux x86-64 and ARM64 controls. The fixture
  decodes V1 and runs a small IA-32 block through the scalar USIR path;
  emission writes AArch64 bytes but does not execute them.
- A GCC `-O2`, `-ffreestanding`, static Linux x86-64 build of this
  fixture measured 42,001 bytes of text/RO data and 4,032 bytes of BSS.
  That BSS contains 2,304 instruction, 288 type, 392 scratch and 1,024
  output bytes (plus alignment). These are host-build measurements, not a
  Switch reservation size; they exclude a target platform, guest memory
  and memory for devices. Per-function compiler stack estimates are not an
  end-to-end stack bound.
- Exoboot's [BPMP build](../Makefile) and [Nyx build](../nyx/Makefile)
  still use `-march=armv4t`. The ARM64 Linux witness is a distinct build
  and cannot serve as either firmware entry. The test memory functions
  and Linux exit syscall are not target platform implementations. Keep
  the host wire pin separate from this CPU-only witness; retain the
  native-disabled fallback.
- A target claim still requires the reviewed A57 entry and owned memory
  contract, an authorized device witness, and recovery to the native
  path. The host measurement does not qualify a combined firmware release
  or change the existing licensing gate.
