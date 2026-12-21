# G10 resource updates and an outstanding one-shot readback

The physical Switch Lite produced **five new guest resource updates**
after the [authenticated client](G10-CLIENT-0409.md). Two subsequent
disable events cleared the output before the capture request arrived.
The 04:27:46 UTC checkpoint has **no readback**. There is no image here
from which to identify an xmessage window.

## Ordering on 21 December 2026 UTC

| Observation or receipt | Result |
| --- | --- |
| 04:09:29.588366 | The separate post-client boundary was producer 1,652 |
| 04:21:49 | The retained observer tail contained resource flush 1,653 |
| 04:22:02.659270 | The [interval verifier](verify_g10_client_interval.py) accepted resource 1,654 after the boundary |
| 04:22:50 | Flushes 1,655 and 1,656 were visible |
| 04:23:50 | Flush 1,657 was visible |
| 04:24:50 | Both disable events 1,658 and 1,659 were visible |
| 04:24:51 | The live owner check still matched the 82,321-byte serial prefix, all eight deliveries and both FIFO endpoints. The last two frame rows were 1,658 and 1,659 |
| 04:26:52 | One transport receipt appeared after the initial receipt wait elapsed. The original host reply confirmed successful signal delivery. Nothing was resent |
| 04:27:46.820176 | Only capture configuration was logged. Last producer and consumer were 1,659. No request-processing or completion event was present |

Observation times bound when data became visible. They are not frame
timestamps. Each selected 24 KiB tail was checked against its own
recorded digest and exact byte range in the retained runner prefix.
The whole prefix identifies resource 4 as 1280×720 with flags 0 and
cursor 5 as 64×64 with flags 1. All five new frames were flushes of
resource 4. Both clears had resource 0. No cursor update, disable or
counter increment can identify the window pixels.

The 1,653 row followed a sample of 7,947,825,304 retired instructions.
The two clears followed 8,019,870,313. The last complete sample at
04:27:46 reached 8,123,909,386 instructions and 1,023,357 calls.
This exceeds the [G09 stop count](../p1-g09-native17-physical-20261220/G09-CLOSED-2326.md).
The two runs have different clocks and intervening work. Counts cannot
prove execution at a particular address.

## Limits

The original diagnostic invokes xmessage with a timeout of 120 guest
seconds. The [xmessage manual](https://manpages.debian.org/unstable/x11-utils/xmessage.1.en.html)
describes the client timeout. The [X server manual](https://manpages.debian.org/trixie/xserver-common/Xserver.1.en.html)
documents the separate screen saver and DPMS options. None of the
retained rows explains why the guest disabled the scanout. The private
[application exit result](guest-output/README.md) is outside the export.

The presenter consumes a signal only at a subsequent presentation and
requires a resource to read pixels. Delivery while idle may remain
pending. The existing run has no second request. No image, authorization
data or private log accompanies this record.

| Checkpoint | SHA-256 |
| --- | --- |
| Resource proof | `02e1892d169312ff7a86b1a9aa1df0cb7678c0a02c13301f151ea7cdca51545c` |
| Post-signal proof | `f273567169ca2f1f1b9550aa716aebc848e0afd2a26c08469d6a854776c3b441` |
| Runner prefix | `2a750e5e8568ca44124caea95fc278d29fa409e681d01f5253a8386fb03e821a` |
| Four configurations and 21 snapshot/request pairs | `3a26b02907518dfeb080c763d6235882d089ceeb07cf6ec4163ffb968a023f64` |
