# G12 first guest prompt and display on the physical Switch Lite

At 13:46:18 UTC on 21 December 2026 the [frozen reader](verify_g12_prefix.py)
verified the first guest prompt. The [same G12 process](README.md) had
completed both module insertions and reported P1GPU-DRIVER-PASS followed
by P1GPU-END. The prompt observation came 52 minutes 32 seconds after
the device launch timestamp. These timestamps come from different clocks.

| Boundary | Verified observation |
| --- | --- |
| Ubuntu | Original virtio_gpu attached, card0 and renderD128 present, card0-Virtual-1 connected with 1280×720 first |
| DRM | One scanout, cap sets 1 and 2, VirGL advertised, context initialization absent |
| Virtual output | hoag-virtual-v1, 1280×720, flip_y=1, linear-full-nearest-crop |
| Presenter | Native 720×1280, guest 1280×720, rotation 0, NVIDIA Tegra X1 (rev B), cpu_upload=0, readback=0 |
| First primary import | Resource 2, texture 1, 1280×720, format 2, flags 1 |
| Last full presentation in the sealed prefix | Producer and consumer 75, 73 resource frames, two clears, no cursor or readback |

The reader verified 273 complete samples, 2,184,967,108 retired instructions
and 271,810 calls. The serial and runner files were read separately.
The 13:46:12 periodic observation, this separate snapshot and the live
owner check show different frame numbers as output progressed.

## During boot

The guest watchdog reported two soft lockups while checking the kernel
and user page tables. Both checks subsequently passed. This also happened
in G10 and G11. Each entry below comes from the original kernel stream,
excluding the later replay of dmesg by the diagnostic.

| Guest seconds | Event |
| ---: | --- |
| 100.481906 | virtio_blk reported 6,291,456 sectors on vda |
| 151.863992 | First watchdog report |
| 170.740007 | First page table check passed |
| 195.863946 | Second watchdog report |
| 204.636051 | Second page table check passed |
| 204.650205 | Kernel ran /init |
| 214.525590 | virtio_gpu initialized |
| 218.194613 | fb0 registered |

## Readiness delivery

The separate owner check matched the retained process arguments, parent,
start times, boot identity and the original 54,524 serial bytes. Only
the runner and supervisor held the input FIFO. One readiness delivery
returned status 0. The guest then echoed the expected 785 bytes after
line-wrap normalization. The four fixture digests passed. The 13:57:12
observation includes G02_GUEST_READINESS_BEGIN.

| Sealed input | SHA-256 |
| --- | --- |
| Prompt snapshot | `e499e95edfb1a8fb4fbdfae579d67188cfea248847d25e78bdcd93f3b7466030` |
| Prompt serial, 54,524 bytes | `aa097a9d15050aed25bad3ec0438050467845ec15e98e43cbc44a413783eba09` |
| Prompt runner, 1,254,033 bytes | `8cdf5bd134c13f5feeeececdd94f65cdfa4dac81f2e849682a5723648a60a950` |
| Prompt configuration | `5567a6f5ffe530cfd3b08e4f1f542c8d429a2b1e653b6546c0f88ea599851c61` |

The host renderer and a guest render node do not establish guest 3D.
The photo at 14:34 Kyiv time preceded G12 and belongs to G11.
No G12 frame or desktop is claimed here.
