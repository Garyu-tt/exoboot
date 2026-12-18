# Native-cache read-only audit of S30 source d664

Source: clean worktree `/workspace/scratch/a6a743c60dfe/skrillex-p1-integrated-runtime`,
HEAD `d664a40d456fafca979ea6f6ea6b8cac2b570455`. No source was changed and no
runtime or regression was started for this audit. The integrated runtime
manifest names that exact source and uses the fixed-cache native configuration.

## What `native syncs` measures

`tests/x64_native_fixed_cache_arena.c` increments one static counter after each
`__builtin___clear_cache(code, code + size)` call. It prints only every 10,000
calls, with the size of that single most recent generated block. This is neither
a retired-instruction counter nor a count of guest TLB flushes, GPU fences,
system calls, interrupt deliveries or total native block executions.

`source/native_code.c:open_code` calls that hook on the ordinary full native
publication/execution path. `skr_native_code_execute_fixed_hit` skips this hook
on a same-PE cache hit and issues an ISB before invoking the code. This exact
hosted configuration defines `SKR_NATIVE_CODE_BARE_METAL_TEST`; its
`skr_native_code_fixed_pe()` returns zero. Thus the real-MPIDR mismatch fallback
cannot explain the observed count in this build.

In the active fixed-cache x64 path (`source/x64_run.c` around the native emit
branch), a miss emits AArch64 into its slot, executes through the full sync
path, and then publishes metadata on success. A hit reuses the existing
machine code. Repeated miss/publication therefore causes repeated syncs. The
counter cannot distinguish first translations from retranslation after an
eviction, changed bytes or a different cache-key budget.

## Actual snapshot arithmetic

Read-only input:
`/workspace/scratch/a6a743c60dfe/s30-physical-snapshot-01/extracted/sample-30-snapshot-01/runner.log`,
snapshot captured 07:49:14Z by root.

The last progress line is 420,605,157 retired / 51,348 calls. At that line the
last preceding sync report is **102,980,000**, followed later by 102,990,000.
The cumulative count at the progress line is consequently bracketed by those
adjacent 10,000-call reports. It is about 0.24484 syncs per retired instruction,
or about 4.084 retired instructions per synchronization call.

The snapshot ends at **104,310,000** syncs, after that last retired progress
line. Dividing 104,310,000 by 420,605,157 gives 0.2480, but the two counters were
not sampled at the same instant. The later 160,820,000 sync observation has no
matching retired snapshot and must not be paired with an estimated 600M
retirement count.

Examples of near-progress cumulative counts:

| Retired | Calls | Preceding sync report |
| ---: | ---: | ---: |
| 400,580,778 | 48,901 | 97,120,000 |
| 404,586,666 | 49,390 | 97,560,000 |
| 408,592,554 | 49,879 | 98,510,000 |
| 412,593,381 | 50,370 | 99,670,000 |
| 416,599,269 | 50,859 | 101,330,000 |
| 420,605,157 | 51,348 | 102,980,000 |

These establish a large number of full publication/sync operations. They do
not establish a cache miss *percentage*, compilation time, time in cache
maintenance, or a dominant cause of wall time: the denominator contains
instructions executed by system handlers as well as generated blocks, and
the log has no total native-block/hit counts or timing breakdown. The
`last_size` samples are 1 in 10,000 operations, not a sum of emitted bytes.

## Concrete code conditions that can create repeated work

1. **128 direct-mapped slots in the recorded build.**
   `source/x64_native_fixed_cache.h:skr_x64_fixed_cache_index` computes
   `((pc >> 1) ^ (pc >> 7)) % 128`. Addresses that differ only above bit 13
   collide at the same slot; matching requires the full PC, so they evict each
   other rather than share code. Each slot has a 64 KiB arena partition, giving
   an 8 MiB arena. The source has an optional two-way mode, but the recorded
   native build flags do not enable `SKR_X64_FIXED_CACHE_2WAY`. Actual collision
   frequency is not observable from the present progress-only PC sampling.

2. **Full fetched window is the cache identity.**
   `skr_x64_fixed_cache_match` compares `available`, the allowed instruction
   limit (with its existing narrow relaxation), system mode, full PC and all
   `available` bytes. With 64 maximum guest instructions and 15 bytes per x86
   instruction, this window is up to **960 bytes**, even for a one-instruction
   block. `publish` preserves that full window. A change beyond the bytes
   actually consumed can therefore force retranslation. This is an explicit
   conservative identity policy; the present snapshot does not prove such a
   change occurred.

3. **Memory operands split blocks.**
   `source/x64_lift.c:lift_block_limit` ends an existing prefix before a memory
   instruction and emits the memory instruction by itself. The execution path
   then stages its address translation and data/fault effects separately. A
   memory-heavy kernel loop consequently has many short generated blocks even
   when its overall retired-instruction count is large. This design explains
   why syncs/retired cannot be interpreted as the native block miss rate.

4. **Fresh page checks and copying still happen on cache hits.**
   Before lookup, `x64_run.c:fetch_paged` performs executable MMU checks and
   copies the window. `stage_fetch_ad` checks the consumed span again for
   accessed/dirty staging; when those bits change it refetches and compares
   the executable window to handle page-table aliases. The memory-instruction
   path also performs data translation/staging. These are concrete repeated
   hot-path operations; their individual wall-time cost is not measured here.

5. **Slice budgets and interrupt shadow can affect a key.**
   The key limit is the lesser of the remaining slice budget and 64, reduced
   to one under the interrupt shadow. A key that does not satisfy the existing
   `limit` relaxation misses. No observed count isolates budget-related misses.

## Explanations ruled out by this source

- **The cache is not reset for every runner slice.**
  `tools/linux/replay_system.c` opens one fixed session before its loop, uses
  `skr_x64_fixed_session_run` for each slice, and ends the session after the
  loop. `x64_run.c` zeroes fixed slots when acquiring a session or when the
  non-session fallback acquires the whole arena. The active session path keeps
  slots across calls.
- **Generic invalidation calls do not flush these fixed slots.**
  `invalidate_all_blocks` clears `SkrBlockCache`, whose `cache_ready` is zero
  for the borrowed native target. It does not clear `borrowed_slots`. Interrupt,
  page-fault and control-register paths calling that helper therefore do not
  by themselves prove fixed-cache invalidation. Fresh fetch and byte comparison
  remain the fixed-cache coherency mechanism.
- **The count is not the number of ISBs or GPU synchronizations.**
  Fixed hits still use ISB but do not increment this counter. Renderer fences
  and native input/network service callbacks do not call this arena hook.

## Minimum evidence still needed before assigning a performance cause

A future separately qualified instrumented run could aggregate native block
executions and hits, misses by reason, code bytes emitted, and elapsed time in
fetch/MMU, lifting, emission, cache maintenance and generated execution. The
existing run should continue unchanged. No counter patch, optimizer, guest
change, replay or physical operation was performed for this read-only audit.
