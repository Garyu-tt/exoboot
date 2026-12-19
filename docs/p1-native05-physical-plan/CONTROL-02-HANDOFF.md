# Native05 CPU control02: preserve nice19 with verified owner self-renice

Root's physical control01 passed its predecessor, host and memory guards but
**never executed the CPU binary**. Its saved raw status is127 and stderr is
`nice: applet not found`; stdout is empty. The script's outer refusal is3.
Those records, the original script and its once-only guard remain unchanged
under `/run/p0/p1-native05-cpu-control-01`. This is a host command availability
failure, not a CPU qualification failure.

The root's subsequent capability read found `renice` and `timeout` available,
with `nice` and `chrt` absent. It chose to preserve the original nice19 policy
by changing only the process setup, rather than add a helper or race an external
renice against a newly created child.

## Fresh02 candidate

Source `tools/p1/native05_cpu_control.sh` now pins the fresh directory:

`/run/p0/p1-native05-cpu-control-02`

Source SHA256:
`8540291f12d31c78977ebd62f09f8466e5e04ee940c35feb5e744e773b94a81c`.

The physical owner must invoke it as its own dedicated process through
`/p0/busybox sh`, **never source it into another shell**. Before forking the
control, it records its own PID and starttime, executes absolute
`renice 19 -p $$`, then reads its own proc stat again. It requires unchanged
starttime and nice field19 (field17 after removing PID/comm) to equal19. The
renice outputs and before/after owner records are retained. Only then does it
create the once-only guard and fork the child. The child inherits the verified
priority and directly executes the existing BusyBox timeout applet.

No other process is reniced; the owner is still executing when its PID is used.
The original binary remains1,130,608bytes with SHA256
`ea5758523a8c942fd31b82abb18785b2baa715347fc1cfb1ceee85f81b16a9bc`.
Stage a distinct regular copy in02; the regular-file guard rejects unexpected
hardlinks. The original01 artifact remains available.

All admission and resource bounds remain unchanged: closed original S33, no
known guest runtime, zero swap, `MemFree - CmaFree >=128+40 MiB`, AS32MiB,
stack1MiB, CPU30s, wall60s with2s grace, and zero core. No RssAnon, file/cache,
COW or theoretical offload credit is introduced. Raw zero, empty stderr and
the exact reciprocal success marker are still required before a CPU pass.

The earlier proposal to omit courtesy niceness was reviewed but **not
committed**. The final policy keeps nice19 through the observed available
applet, following the root's explicit recovery choice.

## Verification scope

All45 offline controls pass. Two new controls execute only a short dedicated
local shell: actual self-renice19 with a child inheriting19 while the test
coordinator's priority remains unchanged, and a simulated renice failure that
refuses before any child is launched. No CPU binary or guest is executed by
those controls. Existing closed-S33, memory and process-reference predicates
remain covered. Source/test hashes are in `control-offline-tests.json`.

Root reviews this small recovery before physical execution. This lane has not
staged02, run it on the Switch, modified the frozen native05 binary, or claimed
a successful physical reciprocal result.
