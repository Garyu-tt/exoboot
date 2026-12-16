# Linux Direct 16 memory preflight

The ABI2 decoder in Skrillex checks the mailbox and its two CRCs. The checks in
`exoboot/core/linux_direct16_ownership.h` apply a separate, stricter policy to
the decoded reservations. A valid mailbox alone gives no right to use memory.

The initial policy covers the no-storage-service configuration only. Each
of the runtime, Fixed128 arena, complete kernel and initramfs reservations,
and every guest bank needs its own exclusive interval. The caller must bind
these to the same generation and digest, report other live intervals, and
establish that the chainloader is inactive. Supplying a copy of the requested
layout as proof of ownership is invalid. The checker compares digests. It
does not compute a lease digest or authenticate an owner.

`bootloader/skrillex_linux_direct16_platform.h` reads the existing Profile13
BDK predicates for the RAM disk, SD, eMMC and USB storage/DMA state. It never
requests a teardown. The aggregate observation replaces any caller-provided
storage-idle bit. This is an observation at a point in time. The memory owner
must also keep those resources idle for the duration of the lease.

## Capacity of the current Nyx windows

| Accounting step | MiB remaining |
| --- | ---: |
| RAM disk and alternate SD DMA buffer, assuming exclusive use | 1408 |
| Exclude PSTORE, BIS cache and BIS lookup, rounded out to 2 MiB blocks | 1020 |
| Exclude runtime (2), native arena (8), kernel (32) and initramfs (2) | 976 |
| Minimum guest RAM in ABI2 | 1536 |

The 976 MiB value is an upper bound before considering additional active
users. No arrangement of banks in these windows can meet the minimum.
The three 512 MiB banks used by QEMU virt each violate the policy. No
high-memory range has been granted by the board. The current A57 identity
map also ends at 4 GiB. Changing only the mailbox cannot resolve this.

The Nyx launch path remains unchanged. A board launcher still needs an
independent owner for sufficient physical RAM, a compatible A57 mapping,
asset identity checks, a matching ABI2 receiver and a qualified recovery path.
Do not deploy the virt runtime to a Switch.

## Targeted checks

Run in a temporary directory for the output binaries. The two tests also run
in the existing R228 ownership workflow.

```sh
d=$(mktemp -d)
for t in exoboot_linux_direct16_ownership skrillex_r228_profile13_platform_ownership
do
    cc -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 -Ibdk "tests/$t.c" -o "$d/$t"
    "$d/$t"
done
```

The tests enumerate aligned blocks, exercise missing or inconsistent receipts,
and verify that simulated busy peripherals veto the plan without any storage
teardown. None of these tests accesses physical DRAM or starts a guest.
