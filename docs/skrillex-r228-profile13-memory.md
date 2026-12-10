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
`0x8107a000..0x816d2ac8`.  The existing profile-10 objects are:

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
   old contents is acceptable.
2. No external payload/chainloader launch is active.
3. The bundle is read completely to `0xb4000000`, its exact size and SHA-256
   are verified, and the input file is closed.
4. `sd_end()` and, if initialized, `emmc_end()` are called; USB mass storage is
   stopped; and every SDMMC/DMA user is proven quiescent before `0xe5000000`
   is reused.  Calling `sd_unmount()` is insufficient because it deliberately
   leaves the controller initialized.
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

There is an additional API-level risk: `sd_end()` and `emmc_end()` return
`void`, while `sdmmc_storage_end()` can fail before disabling the controller.
A future launcher cannot treat the wrapper call alone as proof of quiescence;
it must add or use an observable, fail-closed controller/DMA-idle check before
setting `storage_dma_quiesced = 1`.  Likewise, `ramdisk.c` has a private
`disk_size` but no active-state getter or deinit API, so RAM-disk exclusivity
has to be established by launch-path ownership rather than guessed.

## Fail-closed helper

`bootloader/skrillex_r228_profile13_layout.h` is deliberately pure.  It does
not allocate or clear memory, touch a mailbox, perform cache maintenance, read
storage, or launch a CPU.  It accepts numeric physical spans and three explicit
lease attestations, then checks:

- exact runtime, bundle, and aperture sizes;
- 4 KiB alignment and 64-bit addition overflow;
- pairwise non-overlap;
- the exact proposed physical ranges and their existing map boundaries;
- exact boolean lease attestations (`== 1`, not merely nonzero);
- the canonical bundle SHA-256 supplied by a trusted platform hash facility.

The helper cannot discover whether the RAM disk or DMA engine is active.  A
future hardware integration therefore still needs real subsystem-state checks;
setting the attestations without those checks is not sufficient.

Host acceptance:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Wpedantic \
  tests/skrillex_r228_profile13_layout.c \
  -o build/skrillex_r228_profile13_layout
build/skrillex_r228_profile13_layout
```

The regression covers the valid proposal and rejects null inputs, every size
and alignment mismatch, address overflow, overlap, out-of-map placement,
missing/non-boolean leases, and a mutated digest.  It validates arithmetic and
policy only; it performs no physical-memory access.
