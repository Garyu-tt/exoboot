# Independent S31 launcher review

**PASS for the concrete owned host**, source SHA256
`a384454b7d1da2406e05117ebdeb02a113f14e12bdaa13c1036c5317df121420`.
The reviewer read the complete final launcher and its control harness and
verified all 28 saved stdout/stderr digests for the author's 14 passing
controls. The fixture-function digest also matches its receipt. No new
physical action or additional guest execution was performed by the reviewer.

## Reviewed behavior

The exact boot, root-owned private directories, unchanged S30 dependencies,
original kernel/initrd, read-only compressed base and final RDSSP runtime are
pinned. Both parent and detached supervisor check quiescence and repeat input
validation. The final fresh memory decision precedes creation of the new COW.
The base's verified residency receives poststage credit once; the full guest,
full COW including metadata, backend heap, runtime and GPU allowances remain
reserved, as do all free CMA and the explicit host reserve.

Review identified a gate-revalidation gap after lengthy input hashing. The
final version validates the gate at capacity entry and immediately before
invoking awk, after the memory/mount snapshots. The actual-function controls
replace it at each point and observe refusal before executing a changed gate.

Atomic sample creation, the sealed launcher copy, once-only supervisor
directory, session/TTY/stdin checks and private FIFO avoid reusing an existing
attempt. The supervisor closes inherited descriptors, ignores HUP and uses a
bounded runner. It does not kill unrelated processes or remove old samples.
The read-only observer checks the recorded PID's start time and has a finite
limit. Raw exit status is published before its final wait.

The command uses the unchanged Ubuntu boot inputs, 1536 MiB guest RAM, normal
`graphical.target`, ordinary virtio-block with the verified compressed base,
and a separate 256-MiB maximum COW file. Limits are 7200 seconds with a
five-second TERM grace, eight billion retired instructions and 1.1 million
calls. No guest input or prompt-based stopping is automated.

## Control evidence and limits

[result.json](author-controls/result.json) has SHA256
`5f3a3179aa07d504168186f7d8da0feb92436ae58b3a0eb3ad9e299de9331597`.
[validate.py](author-controls/validate.py) and the raw output pairs preserve
the author's exact local controls. The harness extracts the real functions,
redirects only fixed RAM paths and snapshot files to private scratch, and
uses host GNU/POSIX utilities behind the BusyBox applet interface. Its process
and detached-session checks use real `/proc`; it does not mount filesystems,
run a guest, or touch USB/network configuration.

The controls cover exact argv, missing S30 status, live recorded PID,
unrecorded executable name, success after the owned test process exits,
memory acceptance/refusal, both gate substitutions, attached-session refusal,
detached `/dev/null` success and detached pipe-stdin refusal. They are **not
target BusyBox qualification**. The coordinator must still observe target
syntax/plan checks and fresh parent/child memory admission on the actual boot.

Memory allowances are a launch policy, not a measured upper bound for
proprietary NVIDIA allocations. The mini-preflight's cleanup clear frame is
not guest rendering. Physical S31, KDE and acceleration require their own
results. Component/QEMU timings are not a physical speedup claim.

Machine-readable independent findings are in [review.json](review.json).
