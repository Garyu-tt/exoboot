# R32 - supervised cross-processor diagnostic candidate

The bounded requester performs 256 alternating PING/STATUS exchanges,
pauses after 64 for 100 ms, checks heartbeat progression, and reports
completion or a specific error. Timeouts, generation loss and incorrect
responses are terminal. No automatic reset, remote input or storage I/O.

The callable AArch64 diagnostic uses ordered volatile word access with
DSB SY and requires a trusted caller to supply an aligned, reserved,
non-cacheable mailbox mapping, private stack and monotonic clock. It
does not change the MMU, cache, reset vector, power rails or clocks.
It is not a self-booting image. The freestanding object has 1712 bytes
of text and a memset dependency. The BPMP responder uses R30; physical
BPMP bus callbacks and mapping remain to be qualified.

Host acceptance: 1226004 assertions, 1000 simulated successful runs,
plus timeout, stalled heartbeat, wrong response and generation-change
cases. The actual callable A64 module executed under qemu-aarch64 with
a separately scheduled native Linux responder over MAP_SHARED:
256 exchanges, heartbeat delta 537, error 0. This verifies the protocol
and compiled code, not Tegra cache coherence or physical residency.
The test uses the host's shared-memory implementation.

Hardware next gate: reserve a mailbox outside live DMA/guest mappings,
qualify BPMP access and A57 mapping, then run a supervised preboot
probe with a verified cleanup path. Do not replace the system BPMP
firmware or powergate a running guest. R29 firmware and SD unchanged.
