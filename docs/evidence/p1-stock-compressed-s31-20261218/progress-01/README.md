# Physical S31 progress through 16:33 UTC

These are intermediate observations of the **same running physical guest**,
not a completed boot result. The native runtime is f393/v3, SHA256
`1c4a1519a73cda93bf999d1f8debde4b51918b46579f44e81492257423a1a3f9`.
All five text slices came from the existing `serial-11-ncm-wsl` capture;
no second serial owner was opened. Their consecutive receive offsets cover
38496..54025. `probes.json` retains the returned UTF-8 text and offsets;
`summary.json` records the parsed values and its SHA256.

| Device UTC | Retired | Calls | Observation |
| --- | ---: | ---: | --- |
| 15:59:45 | 328,452,180 | 40,106 | PID 14550/starttime 6181371 running |
| 16:10:30 | 729,033,905 | 89,007 | Same identity; virtio-mmio registration and initramfs unpack begin |
| 16:23:25 | — | — | Same identity; no runtime-stats line requested in this slice |
| 16:24:16 | 1,105,583,085 | 134,973 | Runtime stats and memory; no new process identity read in this slice |
| 16:33:00 | 1,385,995,245 | 169,203 | Same identity; standard virtio_blk reports vda, 6,291,456 sectors |

Every reported runtime-stats sample has `final=0`, status 6 (slice budget
exhausted), valid monotonic clock and zero overflow/accounting-fault flags.
Status 6 here is an ordinary intermediate slice result. The shell's conditional
read produced no final sample raw-status/completion result at the last probe.

The last saved memory sample reports RSS 202,324 KiB, peak RSS 221,536 KiB and
CmaFree 515,072 KiB. The native process still has the original PID/starttime.
The guest's virtio-block registration establishes device discovery; it does not
establish a mounted rootfs, systemd, KDE or guest GPU rendering. The first
tiny preflight cleanup blank remains separately classified as a clear.

The stats expose frequent native emission/full-sync work. Reuse fractions alone
do not identify cache-collision causes or measure compiler time. The separate
Exodus audit and opt-in cache instrumentation must preserve that distinction.
