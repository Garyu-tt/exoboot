# R228 profile 13: proposed 128 MiB Switch memory lease

This document records a bounded physical-layout proposal.  It is not wired to
the Nyx launcher and is not evidence that Linux, the EFI stub, or userspace ran
on a Switch.

## What the current map proves

`bdk/memory_map.h` gives these active or reserved regions below 4 GiB:

| Range | Owner |
| --- | --- |
| `0x80000000..0x80ffffff` | HOS-reserved; never write |
| `0x81000000..0x81ffffff` | Nyx image and BSS |
| `0x82000000..0x91ffffff` | 256 MiB IPL/Nyx heap |
| `0x92000000..` | SMMU heap |
| `0x95000000..0xe4ffffff` | 1280 MiB RAM-disk/chainloader buffer |
| `0xe5000000..0xecffffff` | 128 MiB SDMMC alternate DMA buffer |
| `0xed000000..0xedffffff` | Nyx persistent storage |
| `0xee000000..0xeeffffff` | Nyx resources |
| `0xef000000..0xf0ffffff` | SD/eMMC DMA buffers |
| `0xf1000000..0xf79fffff` | LVGL pools and framebuffers |
| `0xfef00000..0xffffffff` | USB buffers |

There is therefore no unconditional, unnamed 128 MiB hole available while
Nyx is live.  The 256 MiB heap is not a reservation API: its allocator grows
from `0x82000000` and has no independent upper-region lease.  A large static
array is also invalid because Nyx itself is limited to the 16 MiB interval
ending at `0x82000000`.

In the current R228 `build/nyx/nyx.elf`, `arm-none-eabi-nm -an` reports BSS as
`0x8107a000..0x816d2ae8`.  The existing profile-10 objects are:

| Linker symbol | Current span |
| --- | --- |
| `aperture.12` | `0x8107b000..0x8127afff` (2 MiB) |
| `bundle.14` | `0x8127b000..0x812a4cff` (171264 bytes) |
| `runtime.15` | `0x812a5000..0x814a4fff` (2 MiB) |

Profile 13 can reuse the existing runtime object only when profile 10 is not
running.  The helper pins `0x812a5000..0x814a4fff`, so a linker-layout change
fails validation until the new ELF map is reviewed; it does not reserve a new
object and does not increase Nyx BSS.

The only exact 128 MiB interval already named by the map is the SDMMC
alternate DMA buffer.  It may be borrowed only after all storage transfers are
complete and the controller has been ended with `sd_end()`.  `sd_unmount()` is
not equivalent: it leaves the controller initialized.  The bundle must remain
outside this aperture, so the proposal borrows a separate 64 MiB slice of the
RAM-disk region while the partition manager and RAM-disk are inactive.

## Proposed exclusive lease

| Object | Address | Size/capacity | Existing owner being borrowed |
| --- | --- | --- | --- |
| Runtime | `0x812a5000` | exactly 2 MiB | existing profile-10 runtime object |
| Arch kernel-only ESP bundle | `0xb4000000` | exact current size `0x10d3120`; 64 MiB capacity | RAM disk |
| Guest aperture | `0xe5000000` | exactly 128 MiB | SDMMC alternate DMA buffer |

The bundle capacity ends at `0xb8000000`, leaving 128 MiB before the existing
external-payload address `0xc0000000`.  The aperture ends exactly where Nyx
storage begins at `0xed000000`.  Every start address is 4 KiB aligned and all
addresses and sizes fit a 32-bit BPMP pointer.  The validator nevertheless
does its span arithmetic in 64 bits and rejects wraparound.  This matters
because `ccplex_boot_cpu0()` accepts a `u32 entry`, writes the high reset-vector
word as zero, and therefore cannot launch a reset entry above 4 GiB through
the current API.  It does not imply that every mailbox field is 32-bit.

The bundle SHA-256 pinned by the helper is:

```text
7b38b6f53a7fdf708ec5ec7edb58082926e82eef5587e0b954c8f344320b782f
```

This is the reproducible R228 bundle containing the original systemd-boot and
the official Arch `vmlinuz`, but no initramfs, root filesystem, or userspace.

## Required ownership sequence

The layout is safe only if a future launcher establishes all of these facts:

1. No RAM-disk or partition-manager operation is active, and overwriting its
   old contents is acceptable.  `ram_disk_deinit()` must succeed and
   `ram_disk_is_active()` must then be false before claiming the RAM-disk
   lease.
2. No external payload/chainloader launch is active.
3. The bundle is read completely to `0xb4000000`, its exact size and SHA-256
   are verified, and the input file is closed.
4. `sd_end_checked()` and, if used, `emmc_end_checked()` succeed, their
   corresponding `*_is_quiesced()` predicates remain true,
   `usb_device_gadget_ums_is_active()` is false, and
   `usb_device_dma_is_quiesced()` is true before `0xe5000000` is reused.
   Calling `sd_unmount()` is insufficient because it deliberately leaves the
   controller initialized.
5. The 128 MiB aperture is zeroed, then the BPMP performs the existing blocking
   clean+invalidate-by-way operation before starting the A57.
6. No BPMP storage, RAM-disk, payload, or framebuffer operation touches either
   leased span while the A57 is running.
7. After CPU reset/power-gating, BPMP cache is invalidated before telemetry is
   read, and the bundle is hashed again to prove immutability.
8. The storage and RAM-disk leases are released before either subsystem is
   reused; SD may then be reinitialized normally.

The BPMP MMU maps `0x80000000..0xffffffff` cached, readable, writable and
executable.  `bpmp_mmu_maintenance()` operates on all four cache ways and is
blocking.  Those facts explain the required cache handoff, but do not by
themselves prove A57/BPMP coherency for this new 128 MiB workload.

The legacy `sd_end()` and `emmc_end()` APIs still return `void` for ABI
compatibility.  Their lower `sdmmc_storage_end()` call can fail before
disabling the controller, so a future launcher must use the new checked APIs.
They propagate the lower failure and report success only after the storage
initialized flag is clear, the controller's existing `clock_stopped`
completion marker is exactly one, its card-clock marker is clear, and the CAR
clock/reset registers report that the corresponding SDMMC controller is
inactive. Partial, invalid, and inconsistent states fail closed. This is an
observable completion contract, not physical-device test evidence, and it
does not attest that USB mass storage or an unrelated DMA owner is inactive.
The fixed SD/eMMC wrappers still read their SDMMC1/SDMMC4 CAR gates when the
storage context is pointer-less, so a controller left active by an earlier
stage cannot be mistaken for an unused device.

The RAM-disk now has an observable ownership lifecycle. `ram_disk_init()`
rejects nested ownership and invalid sizes; even a partially failed init keeps
the lease active. `ram_disk_deinit()` unmounts when necessary, clears the
FatFS sector count, and only then releases the private active state. A failed
cleanup retains ownership, and all RAM-disk I/O rejects zero-length,
out-of-range, overflowing, inactive, or null-buffer requests. Deinit does not
erase the old RAM contents and does not attest that the separate chainloader
owner is inactive.

USB device DMA now has a fail-closed observation contract as well. Both EDCI
and XDCI mark ownership before controller initialization and release it only
after their normal full teardown observes the controller clock disabled and
the corresponding CAR reset asserted. UMS separately retains an active marker
until that controller observation succeeds. `usb_device_dma_is_quiesced()`
selects the device controller for the running Tegra revision and requires both
the UMS marker and controller observation to be idle. Failed or partial init
retains ownership until a full teardown observes successful CAR readback;
non-boolean observations and incomplete readback remain busy. This is a
software/readback contract, not physical evidence that a particular Switch
completed a USB transaction.

## Fail-closed helper

`bootloader/skrillex_r228_profile13_layout.h` is deliberately platform-pure.
It does not allocate or clear physical memory, perform cache maintenance, read
storage, or launch a CPU.  Its validator accepts numeric physical spans, an
explicit artifact-set selector, and three lease attestations, then checks:

- exact runtime and aperture sizes;
- the exact size/SHA pair for either the canonical bundle
  (`17641760`,
  `7b38b6f53a7fdf708ec5ec7edb58082926e82eef5587e0b954c8f344320b782f`)
  or the production-nokaslr bundle (`17641840`,
  `47bef7f94a304468a5631398f565e6734b8c83754d0fcf00c399311fe8bf3a49`),
  with cross-pairs rejected;
- 4 KiB alignment and 64-bit addition overflow;
- pairwise non-overlap;
- the exact proposed physical ranges and their existing map boundaries;
- exact boolean lease attestations (`== 1`, not merely nonzero);
- the selected bundle SHA-256 supplied by a trusted platform hash facility.

After validation, `skr_r228_profile13_prepare()` can populate only mailbox
words 16, 33, and 320 through 327 in a caller-owned array.  It checks the array
pointer, alignment, extent, and arithmetic before the first write.  It does not
perform a CPU launch or any hardware access.

The helper cannot discover whether the RAM disk or DMA engine is active.  A
future hardware integration therefore still needs real subsystem-state checks;
setting the attestations without those checks is not sufficient.

`bootloader/skrillex_r228_profile13_platform_ownership.h` supplies the narrow
hardware-facing adapter for that check.  Its teardown path first refuses an
active or incompletely stopped USB mass-storage device, then calls the checked
RAM-disk, SD and eMMC teardown APIs and verifies every corresponding predicate.
It rechecks the complete RAM-disk/storage/USB aggregate after the last teardown
so a partial cleanup never becomes an idle attestation.  The observed live
prepare wrapper copies the caller's inputs and derives `storage_dma_quiesced`
only from those real predicates; it ignores the caller-provided value without
modifying the caller's structure.

The adapter is not yet a launcher and deliberately cannot manufacture the
other three live attestations.  In particular, it does not reserve physical
RAM, prove that a chainloader cannot race the launch, make ISO media immutable,
perform cache maintenance, or start/reset the A57.  A `VALID` observed prepare
therefore remains conditional layout evidence, not a physical Switch result.

The adapter regression drives every teardown failure and stale post-teardown
predicate, checks the final USB reactivation guard, and proves that a busy
real observation cannot write the mailbox even when the caller supplied a
true storage bit.  It runs on both host and static AArch64/QEMU builds:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Wpedantic -UNDEBUG \
  -Ibdk -Ibootloader \
  tests/skrillex_r228_profile13_platform_ownership.c \
  -o build/skrillex_r228_profile13_platform_ownership
build/skrillex_r228_profile13_platform_ownership

aarch64-linux-gnu-gcc -static -std=c11 -O2 -Wall -Wextra -Werror \
  -Wpedantic -UNDEBUG -Ibdk -Ibootloader \
  tests/skrillex_r228_profile13_platform_ownership.c \
  -o build/skrillex_r228_profile13_platform_ownership.aarch64
qemu-aarch64 build/skrillex_r228_profile13_platform_ownership.aarch64
```

Host acceptance:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Wpedantic \
  tests/skrillex_r228_profile13_layout.c \
  -o build/skrillex_r228_profile13_layout
build/skrillex_r228_profile13_layout
```

The same source is suitable for a static AArch64 acceptance build:

```sh
aarch64-linux-gnu-gcc -static -std=c11 -O2 -Wall -Wextra -Werror \
  -Wpedantic tests/skrillex_r228_profile13_layout.c \
  -o build/skrillex_r228_profile13_layout.aarch64
qemu-aarch64 build/skrillex_r228_profile13_layout.aarch64
```

The regression covers both accepted artifact sets and rejects null inputs,
every size and alignment mismatch, address overflow, overlap, out-of-map
placement, missing/non-boolean leases, cross-size/SHA pairs, mutated digests,
and invalid mailbox buffers. Every refusal verifies that no mailbox word was
changed. It validates arithmetic and policy only; it performs no physical-
memory access.

## Original Arch live software contract

`bootloader/skrillex_r228_profile13_live_layout.h` is a separate extension;
the package header and its 328-word mailbox remain unchanged. The live helper
requires these exact, independently authenticated artifacts and capacities:

| Input | Exact value |
| --- | --- |
| Live ESP bundle | `0x06262f50` bytes, SHA-256 `67bd87eb3ead72cd2ee8bcd3f39bc4941c357162d0c225046723e99692588c35` |
| Official Arch ISO | `0x4f754000` bytes, SHA-256 `f8afaefe7db7f33017f6b510526f565867b4482977c68e8b2d3b6471f274f468` |
| Software guest aperture | exactly `0x20000000` bytes |

It checks 4 KiB alignment, 64-bit span overflow, all six pairwise overlaps
among runtime, bundle, aperture and ISO, and exact boolean attestations for
exclusive span ownership, storage-DMA quiescence, inactive chainloading and
immutable ISO media. Only after every check succeeds does it add the ISO
pointer in mailbox words 328/329 and size in 330/331. Every rejection occurs
before the first mailbox write.

This is deliberately not a physical-address proposal. The regression uses
synthetic 64-bit non-overlapping spans. No verified Switch layout currently
fits the 1.24 GiB ISO, 98.4 MiB bundle and contiguous 512 MiB aperture while
respecting all active Nyx, storage, framebuffer and USB owners below 4 GiB.
Using memory above 4 GiB or a resident SD block service still requires a
separate, hardware-verified ownership and cache-coherency contract.

Host and static AArch64 acceptance use
`tests/skrillex_r228_profile13_live_layout.c`; the test covers 35 rejection
cases, both compilers, all pairwise overlaps, mutated hashes, invalid mailbox
buffers, and proves that the old prepare helper leaves words 328 through 331
untouched.

The storage ownership regression is also host-safe: it executes the checked
SD/eMMC wrappers, forces lower-end, unmount, pointer-less/CAR-active, and
post-end CAR failures, and exercises the real RAM-disk lifecycle with stubbed
FatFS metadata calls. It never reads or writes the physical RAM aperture:

```sh
cc -std=gnu11 -O2 -Wall -Wextra -Werror -Wpedantic -fno-builtin \
  -ffunction-sections -fdata-sections -Ibdk -I. \
  -include tests/exoboot_storage_gfx_stub.h \
  tests/exoboot_storage_ownership.c bdk/storage/ramdisk.c \
  bdk/storage/sd.c bdk/storage/emmc.c -Wl,--gc-sections \
  -o build/exoboot_storage_ownership
build/exoboot_storage_ownership
```

The pure USB observation policy is host- and AArch64-safe. The Nyx firmware
build additionally compiles the real EDCI/XDCI CAR readback and ownership
transitions:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Wpedantic -Ibdk \
  tests/exoboot_usb_ownership.c -o build/exoboot_usb_ownership
build/exoboot_usb_ownership
```
