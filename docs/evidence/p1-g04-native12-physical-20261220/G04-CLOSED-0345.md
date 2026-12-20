# Physical G04 Native12 stopped in the stock Mesa userspace path

G04 naturally exited at **2026-12-20 03:45:22 UTC** with runner status
3 after the [first Xorg status](G04-STATUS-0335.md). There was no second
status, client delivery, capture request or host stop. The original guest
kernel reported a rejected graphics command. The CPU runner separately
stopped on an unsupported instruction. There is no evidence that one
caused the other.

| Terminal record | Value |
|---|---|
| RIP | `00007a22bce1a990` |
| Opcode prefix | `0f` |
| Complete 15-byte fingerprint SHA-256 | `1212c1a720fc14bb521b66eaf0644b2f206c3983cf1c2961753e229880545143` |
| Retired instructions | 5379814652 |
| Calls and results | 667486 each |
| Runner time | 9414149074742 ns |
| Accounting faults and counter overflow | 0 |
| Block read and write | 84005888 and 0 bytes |
| GPU commands, rejected, backend failures | 3272, 1, 0 |
| Contexts created and destroyed | 6 each |
| Final producer and consumer | 1632 each, including reset clear |

The last 104 guest bytes following the status prompt were one complete
DRM record at guest time 606.165502. It reported response 0x1205
(ERR_INVALID_PARAMETER) for command 0x109 (GET_CAPSET). The error
does not identify the capset ID, version, buffer sizes or the actual
cause of rejection. The GPU closed successfully. The sole texture
import was resource 2. There were 1629 resource frames, three clears
and no cursor frames. The capture path closed without a request or a
published image, recording closed_without_resource and code 125.
There is no physical Xorg image, authenticated xdpyinfo, visible xmessage,
KDE or guest 3D result in this run.

## Terminal snapshot

Local snapshot `proof-20261220T034619.633214Z` has SHA-256
`8b2bd9b698d449bf913bc3a7b31318f85eaf32b542d848eb8d8bd60acf126cc8`
for snapshot.json. The [metadata-only report](g04-closure.json) includes
the pinned serial, runner and memory digests. The reader observed 53
snapshots with 1334 recorded exchanges. Eight ranges grew between HEAD
and GET. The saved bytes in each observation were checked directly against
the terminal logs. All 52 earlier prefixes matched. There were 673 paired
runtime and fixed-cache records, including the terminal pair, and 314
samples of memory. Periodic samples do not establish peak host use.

The independent post-run inspection 0058 used the existing receiver.
It confirmed the same ARM64 boot, the absence of the recorded runner,
supervisor and memory sampler, the end time, raw status and the exact
launcher, argv, serial and runner hashes. The restricted HTTP service
was still present at this observation. MemFree minus CmaFree was
2027988 KiB and SwapTotal was zero. This single reading before staging
does not admit a subsequent launch.

## Offline verification

With G04_ARCHIVE set to the retained observation directory, run the
following commands here. They do not operate any device.

```sh
python3 -B verify_g04_closed.py "$G04_ARCHIVE" | cmp - g04-closure.json
python3 -B -m unittest -v test_g04_closed
python3 -B -O -m unittest -v test_g04_closed
```

The seven tests exercise both intact and changed records. Preserve all
raw guest and host logs privately. The completed G04 reservations and
the older G03 reservations are consumed.
