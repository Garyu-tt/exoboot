# Physical G03 kernel, VirtIO GPU and prompt confirmed

The [selected records and local file hashes](G03-PROMPT-2229.json) bind
this checkpoint to Native11 PID 24731, tick 16894479, on the same host
boot as [the launch](HANDOFF.md). Local p0/p1-g03-prep-12-01 contains
proof-20261219T222919.313608Z. This is a private, non-atomic HTTP snapshot
with identity reads before and after the log reads. Repeated kernel lines
from the diagnostic dmesg dump are deduplicated in the selected records.

Both W+X page walks completed despite the watchdog warnings. The original
Ubuntu kernel ran /init at guest time 208.794757. The guest then loaded the
original driver, exposed card0 and renderD128 and switched to virtio_gpudrmfb.
The VirGL feature and two capsets are advertised. Import was resource 2,
texture 1, 1280 by 720, flags 1. The first 129 presenter frames in the
snapshot comprise 127 resource frames and two clears. The physical screen
and the guest renderer still require separate evidence.

Command 0016 confirmed the identical 54,006-byte serial prefix on Switch,
both exact P1GPU success records and a live guest prompt ending in ESC[6n.
Switch uptime was 172175 s. The only observed input FIFO handles were
supervisor 24200 fd 8 and runner 24731 fd 0. The process and argv were
unchanged. At this later read producer and consumer were both 140.

Command 0017 at 22:29:36 UTC invoked the staged, hash-checked G03 sender
for readiness once. Its host writer returned 0 and identity remained stable.
The first subsequent observation (054) contained only the echoed payload.
Observation 059 at 22:35:14 UTC contained these new guest records.

```text
/init: OK
/bin/busybox: OK
/p1/gpu-modules/virtio_dma_buf.ko: OK
/p1/gpu-modules/virtio-gpu.ko: OK
```

Local observation-loop-01/059.stdout SHA-256
494d9c1e3ef5f22cc6be2c471daba143d247e7981a859bbfb9ab41dd4e1dd736.
The guest had executed 2,439,322,500 instructions in 303,391 calls with
zero accounting faults. Never repeat readiness. Confirm Xorg help status
and actual readiness completion before any start action. Use the same
sole guarded receiver, live owner and fresh prompt checks for each action.

Separate WSL AMD64 control using the original disk's Xorg, loader and
libraries returned 0 for -help with empty stdout and 6,666 stderr bytes,
SHA-256 0efe03b4ce1d1a9c30cee92d07b8c86426b88d3fcb52abeb7ad75423f8a8997b.
This control does not establish guest execution. The later optional
[Skrillex submit counters](https://github.com/Garyu-tt/skrillex/commit/a86db97d5a4b20fd3a66e9defdacc00d938f59f5)
are absent from the pinned running binary. YodaBR memory ingest of the
0017 checkpoint timed out. Its delivery is unknown.
