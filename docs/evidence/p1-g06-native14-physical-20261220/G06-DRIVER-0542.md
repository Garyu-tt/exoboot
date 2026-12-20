# G06 original VirtIO GPU driver and first prompt

The [Native14 physical run](G06-START-0450.md) reached the original
Ubuntu VirtIO GPU module and the first diagnostic prompt on 20 December
2026. A [prefix check](G06-PROOFS.md) verified the order of the five
module and identity probes, the driver binding and DRM output before
any guest command. No client, graphical desktop, renderer or panel
orientation result follows from this checkpoint.

## Guest observations

These times use the guest kernel clock. The diagnostic script later prints
a copy of dmesg. Its repeated lines describe the same boot.

| Guest seconds | Event |
| ---: | --- |
| 72.166907 / 72.211391 | MMIO block and GPU ranges registered on IRQs 5 and 9 |
| 100.845102 | vda reported 6,291,456 sectors, each 512 bytes |
| 151.867105 | Watchdog soft lockup for 26 seconds in note_page during the page table walk |
| 170.564105 | First W+X mapping check passed |
| 195.867087 | Watchdog soft lockup for 24 seconds in ptdump_pte_entry |
| 204.158559 | Second mapping check passed |
| 204.171576 | Kernel started /init |
| 213.861292 / 213.866958 | Capset IDs 1 and 2, max versions 1 and 2, sizes 308 and 1,408 bytes |
| 213.927190 | DRM initialized virtio_gpu on the second MMIO device, minor 0 |
| 217.565211 | fb0 registered as virtio_gpudrmfb |

The four retained pre-input snapshots have the same runner identity.
No guest input or intervention was used to advance past the watchdog
warnings. Both mapping checks completed. The binding probe found card0
and renderD128. Virtual-1 was connected with first mode 1280×720 and
VirGL advertised. Both the driver-pass and end markers preceded the
single prompt, including its cursor-position query.

## First prompt snapshot at 05:42:43.753383 UTC

The 272 runtime samples reached 2,176,988,395 instructions and 270,860
calls without accounting faults. The last paired cache row contained
964,235,705 lookups, 480,178,742 prefix hits, 218,455,292 full hits and
265,601,671 misses. The host imported resource 2, texture 1, 1280×720,
format 2 and flags 1. Its frame 91 had producer and consumer 91,
89 resource frames, two clears, zero cursor frames and no readback.
This was the console phase. No signal or capture was requested.

| Private input | SHA-256 |
| --- | --- |
| Snapshot | `3bd65452c3f95f4a466cff1e8c6ce72952cbb209f0d732e2e628b9c0e603a0b1` |
| 54,512-byte guest log | `399ab18e5488d51151a75c84e6c9f59984e34ae9acf3aba869e08023c6caaf11` |
| 1,245,391-byte runner log | `0eb075f187455e8cf24946ba3f01279058d1a567342abb013f77514d7093cbda` |
| Memory samples | `b124b3f3238922e92764dd7f5ffb5037c968f3f62c0280d0d58ddcd9716ff4c6` |

Command 0076 confirmed the same 54,512-byte log and hash on the console.
Its live PID 20418 still had parent 19716, start tick 19505301 and the
identical argument vector. The input FIFO had zero queued bytes and
only the supervisor's fd 8 and runner's fd 0. No earlier delivery
directory existed for this run.

Command 0077 was transmitted once at 05:43:09 UTC. The pinned sender
reported status zero and stable identity. That record only establishes
delivery. The readiness evidence must come from the guest itself.
