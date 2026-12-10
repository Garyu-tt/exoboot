# R31 - independently scheduled IPC peers

The R30 mailbox is now exercised over MAP_SHARED memory by separate
processes, with lock-free sequentially consistent 32-bit atomic access.
The native x86-64 responder and native or QEMU-user AArch64 requester
exchange 4096 PING/STATUS requests. At request 1024 the requester
pauses for 100 ms, while the responder continues advancing heartbeat.
The responder also continues for 128 ticks after the requester exits.
Timeouts bound the test and the parent reaps its child.

Local WSL acceptance: native/native 4096 responses, heartbeat delta 519;
native/AArch64 4096 responses, heartbeat delta 549; both PASS and 128
ticks after exit. Heartbeat counts depend on scheduling and are not
physical BPMP throughput. AArch64 is a statically linked Linux test
running through qemu-aarch64, not a Tegra firmware or FreeBSD boot.

Hardware audit: ccplex_boot_cpu0 and ccplex_powergate_cpu0 manage the
cluster rails, resets and clocks; they must not run against a live guest.
Existing R227 starts a pinned A57 image in Nyx-owned memory and powers
it down before readback. BPMP cache maintenance is blocking and existing
DRAM mapping is write-through cached. Neither POSIX atomics nor the
existing post-stop cache invalidation proves concurrent Tegra coherency.
A supervised preboot probe needs reserved memory, ordered hardware bus
callbacks, verified cache handling and safe cleanup. No change to boot,
power management, USB runtime, SD or active firmware in R31.
