# G12 first completed primary capture after the Xorg client command

**The original display query succeeded. The captured blue window
does not contain white text.** The independent review of the later
photo found one bright line that could not be transcribed. This
distinction is critical for the next physical run.

## Sequence on 21 December 2026

| UTC | Evidence |
| --- | --- |
| 15:53:18 | [READY on display 0](G12-READY-1553.md), primary 4, cursor 5, frame 1646 |
| 16:37:18 | Original xdpyinfo returned 0 with authentication on display 0, VT 2. The xmessage supervisor acknowledged dispatch |
| 16:37:20 | Separate snapshot still at frame 1646, 7,443,644,843 instructions and 928,430 calls |
| 16:37:57 | One successful host signal receipt with unchanged owner, serial digest and last primary |
| 16:42:03 | First photo file received with the cursor, a dark field and no window text |
| 16:51:12 | The short observer tail contained flush 1649 |
| 16:51:19 | Second photo file received with a blue window and a bright line |
| 16:51:58 | Full observation through 1651 confirmed a request after 1646, one readback at 1647 and immediate completion |
| 16:52:40 | Host receipt verified publication of exactly the five permitted files to the existing USB reader |

Times record observations and file arrivals. They cannot establish
the camera exposure time. At the point of acceptance the last
complete runtime sample reported 7,811,857,001 instructions.
Flushes 1647 and 1648 followed that sample. Flush 1649 followed
7,827,865,510 instructions. Flushes 1650 and 1651 followed
7,843,868,891. A 24 KiB tail can miss an entire capture.
The four full observations and [collection review](window/collection-review.json)
establish the producer interval. No second signal was issued.

## What was measured

The application query, the supervisor acknowledgment, the first
post-dispatch presentation and the pixels have separate checks.
The zero client status concerns xdpyinfo. The snapshot sequence
shows 1,643 primary frames at the boundary, one cursor frame and two
clears. The next primary flush had producer and consumer 1,647 and
resource counter 1,644. The saved frame came from the composed back
buffer with a full 1280 × 720 resource, rotation 0 and vertical
compensation. The original 720 × 1280 P6 is kept privately with its
[metadata](window/frame.json). Its digest is
`e3c0618681c213fdeb39683d43e9a73fa6454cd438f2b8965143165236ffcfe4`.

The [independent pixel check](window/README.md) found a blue area
consistent with 520 × 140 and no foreground brighter than the requested
background. The [marker result](window/geometry-01.json) was
`no_complete_prefix`, exit 2. Both the positive collection check and
the negative marker result were reproduced with Python optimization.
The saved image cannot establish execution of a particular marker.

The first photo showed an approximately 62 × 64 dark cursor field in
guest coordinates. On the second photo, an independent reader estimated
the panel corners as (874,503), (870,1578), (270,1595), (243,501) in
handheld order. The blue window corners were (837,542), (836,988),
(715,989), (717,541). These manual points yield about 517 × 141
in the 1280 × 720 plane. The line appears left to right with the
D-pad on the left. Its estimated width of 427 guest pixels is
consistent with 71 cells at six pixels each. The 720-column producer
samples only 3.375 columns per six-pixel cell on average.
No exact text, unique run identifier, camera-to-frame identity,
guest 3D or Plasma session is claimed. No user photographs, guest
commands, raw session logs or access credentials are included.
