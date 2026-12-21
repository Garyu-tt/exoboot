# G11 closed at the instruction limit on Hoag

The original X server reached READY. The [authenticated display query](G11-CLIENT-1226.md)
succeeded. The xmessage supervisor acknowledged dispatch, but there was
no subsequent primary presentation. This run supplies no image of its window.

## Physical stop on 21 December 2026

| UTC or counter | Observation |
| --- | --- |
| 06:31:32–12:39:14 | Same boot and Native18 runner for 22,062 wall seconds |
| 12:26:56 | Independent post-client boundary, 11,645,752,535 instructions |
| 12:27:24 | Host receipt for one readback request |
| 12:39:14 | 12,000,000,000 retired, 1,561,790 calls, runtime status 6, raw status 3 |
| 12:39:32 | Terminal snapshot, both status and end timestamp present |
| 12:40:10 | Separate host check found no runner, supervisor or memory sampler |

The runner recorded the request after frame 16,066. Presentation 16,067
was a reset clear with no primary or cursor. Its readback flag was zero.
The presenter closed with `closed_without_resource` (125), no readbacks,
16,063 resource presentations, one cursor frame and three clears. No
capture was exported. The logs do not establish when the runner first
serviced the signal. The last 354,247,465 instructions following the
sampled boundary provided no upper bound for the next client update.

The [terminal replay](g11-terminal.json) covers all 17 snapshots and
434 recorded requests. The two Python modes agreed byte for byte.
The readings are sequential. A separate live check matched the boot,
server start tick, initial runner record, argument vector, three final
file digests, exit status and end timestamp. At that check MemFree minus
CmaFree was 1,925,848 KiB with no swap.
The independent checks have different scopes. Replay alone cannot
establish current process liveness.

## Reproduction from the retained archive

Run in the [derived echo reader](echo/) with the original manifest
configuration and the archive of ordered observations. Keep the underlying
logs, guest commands, credentials and photos private. The public index
contains only directory names and metadata digests.

```sh
python3 -B verify_g11_closed.py "$ARCHIVE" --config "$CONFIG" \
  --closure-pins "$PINS" --closure-pins-sha256 1f0ebfd160d09010a6c9abd79919dc9d192d2915eaf75303066fbfd90620fdd1
```

| File | SHA-256 |
| --- | --- |
| [Ordered snapshots](closure-index.json) | `d2ab12f4717979437155668626dfd866f09c0fdd4814c822530c86deef8f5d1f` |
| [Closure inputs](closure-pins.json) | `1f0ebfd160d09010a6c9abd79919dc9d192d2915eaf75303066fbfd90620fdd1` |
| [Replayed report](g11-terminal.json) | `47a313c45b2ce77e9512d8c4874687c6637590fd9d25e4a6d0b6964a6199ddbb` |
| Private host receipt | `809be5e7009ce6e623120c8847813ac4a72bf1befadc9106c108c665664d3bdf` |

## Frame shape and cursor

The handheld photograph named 14:34:18 local time shows the X-shaped
pointer and a dark area without visible message text. In a 1440 × 2560
camera frame the active panel corners were estimated at (188,891),
(1298,859), (1307,1489) and (203,1508). Applying their planar transform
to the approximate bounds (733,1177)–(787,1232) gives about 62 × 63
guest pixels. This agrees with a square cursor. The photo cannot be
assigned to a specific producer or used to validate an absent marker.

The import record for cursor resource 5 had size 64 × 64, format 2,
flags 1. [The source review](G11-CURSOR.md) identifies forced opacity
in this path. Recoverable source alpha has yet to be demonstrated.
The guest remains at 1280 × 720, with a 720 × 1280 native viewport and
`wide-y` at 0 degrees. No KDE session or guest 3D was established.
