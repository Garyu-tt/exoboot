# Capacity of a later stock Ubuntu boot

**The current admission policy refuses the requested launch at the historical
G04 reading.** Its 2,033,096 KiB of ordinary free RAM left 9,672 KiB over
the G04 threshold. Retaining that policy and requiring a new 128 MiB COW
raises the poststage threshold to **2,154,496 KiB**, a deficit of 121,400 KiB.
Changing only the backing parameter cannot fix the startup term. The existing
awk predicate independently returns exit 3 for all three candidate values.

Separating phase lifetimes reduces a *conditional* estimate. A physical upper
bound cannot be established from the present allocation contracts. No live
measurement, admission code change, deletion or release of previous data is
part of this analysis.

## Reproduce from this directory

Use sibling directories named exoboot and skrillex at commits 61cb048 and 791d3d2, respectively.

```sh
python3 -B -m unittest -v
python3 -B phase_memory.py ../../../.. | cmp - comparison.json
python3 -B phase_memory.py ../../../.. --extra-kib 37884
```

The CLI checks source signatures and operation order across both source trees
and emits the exact file hashes and line numbers. The last example charges
another 38,792,704-byte expanded initrd if a new copy is needed. The unit test
uses synthetic meminfo solely to exercise the existing awk formula. There is
no read of a running host. A changed input requires renewed review.

## Reservation model

Use the historical final *difference* from
`p1-g04-native12-physical-20261220/G04-START-0108.md`. Retain all free CMA,
zero swap, no Cached or MemAvailable credit and no recovery from old data.
The optimistic poststage case assumes the existing immutable base has all
682,307,584 page-rounded bytes resident, together with the kernel, expanded
S35 initrd and runtime files. Reverify identities, residency and swap for
any future admission. Additional files and growth must be charged separately.

| Persistent reservation | MiB |
|---|---:|
| Profile16 guest, even before mapping | 1,536 |
| Host reserve | 128 |
| Capture reserve | 8 |
| G04 evidence reserve | 16 |
| Compressed backend, even before attach | 8 |
| Core execution state, including executable arena | 24 |
| Total before COW and phase-specific costs | 1,720 |

The historical S35 gate used 136 MiB for host and capture. This comparison
retains the additional 16 MiB evidence reservation from G04. The independent
32 MiB S35 prestage allowance for the transfer, extraction and controls remains
separate. It must still cover the actual transfer. Expanded initrd residency
cannot be assumed merely because an earlier sample used it.

The S32/S35 280 MiB startup policy splits exactly into 24 MiB core,
128 MiB decoder allowance, 120,614,296 input bytes and 13,603,432 bytes
of further margin. The input copies are 15,128,968 bytes of bzImage,
38,792,704 bytes of expanded initrd and 66,692,624 bytes of ELF. They
coexist until the last RNG/header read. The model additionally charges
the maximum 4 KiB page span of each potentially unaligned payload, for
120,631,296 bytes total. The full inherited startup margin remains charged
through device attachment. Startup and steady reservations had separate
lifetimes in the original policy.

## Phase evidence

1. In Skrillex `tools/linux/replay.c` lines 515–570 the original files are
   read and native decompression precedes profile setup. In
   `replay_kernel_zstd.c` lines 72–82 the decoder is released after the
   one-shot decode. Window log 27 is a decoder setting. The 128 MiB amount
   is an inherited allowance, with no measured allocator upper bound.
2. `replay_profile16.c` lines 26–31, 57–65 and 113–135 map three
   512 MiB banks plus 2 MiB alignment space per bank. The model charges
   all 6 MiB even though those virtual guard areas need not be resident.
   The staging payload is 2 + 16 + 38 MiB. Its full mapping is 58 MiB.
   Installation uses the guest banks. No second 1,536 MiB copy exists.
   The staging munmap return value is unchecked.
3. `replay.c` lines 630–717 install the ELF, open the compressed disk and
   COW, and attach network, presenter, GPU and input. The S35 shell creates
   the empty tmpfs before starting the process. The COW file itself is
   opened inside `replay_compressed_disk.c` lines 212–283. Its two maps
   and header precede 2,041 slots. Initial header and first map cover only
   200 KiB, but the model charges **all 128 MiB from attachment onward**.
   The 134,164,480-byte file length and data capacity differ. The reserved
   backend includes a separate bounded disk decoder.
4. The presenter and EGL/VirGL initialization coexist with all three
   input copies. The actual CPU shadow allocator is reached by guest
   ATTACH_BACKING requests. `replay.c` lines 754–809 copy the entry, set
   up RNG, release all three owners, then enter guest execution. GPU
   command buffers are charged separately during execution. The conservative
   combined page span of a 1 MiB request, its submitted words and a 64 KiB
   plus 24-byte response is 2,128 KiB.

## Conditional numbers

For this table the backing allowance must include **all persistent host
shadow and scatter/gather allocations**, their allocator overhead and page
rounding. The allocation path must actually release temporary pages at the
boundaries described above. These assumptions are unverified on the current
runtime. All figures below are KiB. Negative margins mean refusal.

| Backing MiB | Decode | Install | COW / GPU / RNG | Execute | Poststage margin | Prestage margin |
|---:|---:|---:|---:|---:|---:|---:|
| 96 | 2,023,444 | 1,957,908 | 2,029,588 | 1,998,928 | +3,508 | −29,260 |
| 128 | 2,023,444 | 1,957,908 | 2,029,588 | 2,031,696 | +1,400 | −31,368 |
| 256 | 2,023,444 | 1,957,908 | 2,029,588 | 2,162,768 | −129,672 | −162,440 |

Even 96 MiB cannot lower the COW/GPU/RNG peak. Every prestage case fails
at the historical reading. That reading predates later log growth and
cannot authorize another run.

## Remaining proof obligations

- C `free` and `ZSTD_freeDCtx` end object ownership. Allocator caches,
  arenas and fragmentation can keep their storage resident. With retained
  input pages alone the 96 MiB case is short by 83,636 KiB. With the full
  decoder allowance retained through attachment it is short by 127,564 KiB.
  These are sensitivities, with no claim those pages actually stayed live.
  A future implementation could use dedicated mappings with checked unmaps
  for all large owners and a bounded static decoder workspace. Validate both
  success and cleanup paths before claiming any release.
- In `source/virtio_gpu.c` lines 239–243 and 394–436 the stock byte check
  covers the shadow payload. The separate LP64 BackingEntry arrays allow
  up to 1,024 × 16,384 × 16 bytes, or 256 MiB of payload. No minimum
  4 KiB span is enforced for each entry. This is an upper envelope, not
  observed Plasma usage. Restricting only the shadow leaves these arrays
  outside the estimate. A future aggregate bound must also include pending
  allocations and failed operations.
- The inherited host and core reservations remain policy choices. General
  allocations in the NVIDIA driver, the renderer and other libraries have
  no strict source bound in this audit. Preserve the actual hardware checks,
  exclusive ownership, identity and allocation verification, evidence space,
  original controls and launch gates. A positive conditional margin alone
  establishes neither memory safety nor desktop readiness.
