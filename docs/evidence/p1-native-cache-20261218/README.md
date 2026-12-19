# S30 native-cache read-only audit

This packet audits the **frozen d664 S30 source**, not a newly executed candidate.
No runtime, guest, cache setting, clock, physical interface or shared checkout
was changed. The current local worktree later gained an evidence-only commit;
all nine inspected source files were independently compared byte for byte to
`d664a40d456fafca979ea6f6ea6b8cac2b570455` and hashed in the JSON receipt.

`independent-cache-review.md` is the userspace agent's original read-only review.
The CPU reviewer checked its counter, fixed-session, identity-window, singleton
memory block and generic-invalidation conclusions against the exact source. The
actual successful ARM64 compiler command and forced-include cache configuration
are retained. This build uses 128 direct-mapped slots, an 8 MiB arena, and the
hosted coherent-context test adapter. It does not enable the existing two-way
mode.

## What the existing counter proves

`native syncs` counts calls after `__builtin___clear_cache` on the full native
publication/execution path. Same-context fixed-cache hits skip that hook and
still execute an ISB. The configured `skr_native_code_fixed_pe()` is always zero,
so a real MPIDR migration fallback does not explain these counts in this build.
The count includes first publication and repeated publication; it is not a
retired-instruction count, generic invalidation count, or hit/miss percentage.

The original snapshot's last progress line is 420,605,157 retired / 51,348 calls.
Its adjacent sync reports bracket the counter at **102,980,000–102,989,999**.
The snapshot ends later at 104,310,000 syncs; that later number must not be treated
as a simultaneous sample. The retained live monitor06 sequentially reads progress
721,038,619 / 88,030 and then the latest sync report 192,410,000 at host uptime
33581.49. Those sequential reads are also not an atomic counter pair.

## Concrete repeated-work conditions and exclusions

The index `((pc >> 1) ^ (pc >> 7)) % 128` ignores PC bits above bit 13, so distant
code addresses can collide. Fixed identity compares a fresh executable window of
up to 960 bytes even for a short block, and also compares a budget/shadow-dependent
instruction limit. Memory instructions are isolated into single-instruction
blocks to preserve fault behavior. Fetch/MMU checks and accessed/dirty staging
run even on hits. These mechanisms are present in source; their frequencies and
individual wall costs were not captured.

One fixed session persists across runner slices. Generic `invalidate_all_blocks`
clears the disabled generic block cache, not the fixed slots. Therefore neither
per-slice reset nor every control-register/interrupt invalidation is an evidenced
explanation. The large sync count establishes substantial publication activity,
but the existing log has no aggregate native blocks, cache hits, reason counters,
or per-stage timings with which to establish a dominant performance cause.

No speculative optimizer is included. A separately qualified opt-in adapter can
aggregate the **existing** per-slice `native_blocks` and `cache_hits` with coherent
progress and host monotonic elapsed time, preserving the current source and
default output. That is a proposed observation boundary, not a result in this
packet.
