# G10 original Xorg help and setup on Switch Lite

The original Ubuntu x86-64 Xorg help command returned **0** on
21 December 2026. The guest returned a second prompt by 01:51:56 UTC.
The [original driver check](G10-DRIVER-0112.md), one readiness delivery,
[visible kernel console](handheld/console/README.md) and this result are
from the same process, same boot and same read-only root.

## Readiness

* After the normalized 785-byte readiness echo, guest output contained
  all four fixture checks and exactly one readiness begin. The earlier
  01:23 observation did not yet include all device rows.
* At 01:27 the 6,291,456-sector device reported read-only. The connector
  reported 1280×720. The kernel mounted the original ext4 read-only.
* At 01:42 the serial prefix was unchanged. During the preceding
  15 minutes the runtime retired another 504,269,580 instructions.
  The original started anchor was preserved. The later observation
  is a progress sample, separate from the milestone.
* At 01:51 the [reader](verify_g10_readiness.py) checked six unmodified
  files in order, including both Xorg modules and the three client tools.
  The original stdout contained zero bytes. The 6,666 stderr bytes
  matched SHA-256 `0efe03b4ce1d1a9c30cee92d07b8c86426b88d3fcb52abeb7ad75423f8a8997b`.
  Completion included the guest timeout setting of 60 seconds, exit 0,
  no server started and no frame claimed. The last of 430 paired samples
  reported 3,441,634,784 retired instructions and 427,004 calls. Producer
  and consumer were at 786. The later live owner check reached 827.

## Setup and start input

The sender delivered the setup command once. The normalized 795-byte
echo was followed by G10_XORG_SEALED and the third prompt. A separate
live identity check reached frame 939. It checked the argument vector,
process pair, sole input endpoints, two prior delivery records and the
exact 67,555-byte prompt prefix before the single start delivery.

By 01:58:56 UTC the guest had emitted the expected echo of the 650-byte
start command and all six ordered manifest responses. The serial prefix
grew by 837 bytes, including terminal wrapping. The last of 455 paired
samples reported 3,641,733,042 instructions and 452,199 calls.
This cut precedes the supervisor dispatch and any status request. It
provides no display readiness, authenticated client or application frame.

## Retained observations

| UTC | Event | Serial bytes | Snapshot SHA-256 |
| --- | --- | ---: | --- |
| 01:23:15.941050 | Readiness began | 55,542 | `be7770c8d892246a05dba8323a00e3cd3590265cc611ec0bb8772fae97722fa3` |
| 01:27:11.006951 | Read-only mount | 58,485 | `9c51eef9e574191f89ef9338990a8264fccf677ea568a22193169002225a289a` |
| 01:42:12.429559 | No serial growth | 58,485 | `fe7cf06ea27c197924ea0228759b998c766d2c8d1745b990628a73e86a822531` |
| 01:51:56.156430 | Help and prompt | 66,688 | `22b44650d3d01c4627653ff4f6d20036242b9e85747a08c85c800b47baea8dc9` |
| 01:54:57.521462 | Setup and prompt | 67,555 | `00606e06f74556508dd62a10b6d729b44fa649a27b4b7f80b9978ab1e094c7e3` |
| 01:58:56.787321 | Manifest responses | 68,392 | `e4b2a92f77a12f1be785b29e63559aa1fddee26f58750cf3407c8104bb61b50f` |

The [frozen reader](verify_physical_g10.py) binds the four milestones
in order. All eleven private snapshot and request pairs were compared
with their independent acquisition digests. No private transcript,
authorization file or transport details are included here.

| Proof configuration | SHA-256 |
| --- | --- |
| 01 prompt | `a165add31717085f557c440b07b394d59c738f311c23d7fe0f55181b3c03102d` |
| 02 started | `b66442c274ce2b17b0f93ac9d02fa401e6db8e60552e472b6de75b7c4ee2d05d` |
| 03 readiness | `db60b9fdb1572bab27fdd978770cf7ad604b093c0d7134da9418621c7d488c42` |
| 04 manifests | `10ceb669e26748f062e4e6984dfd7fba3d3f5d8d9bd7ec8f8f042f695b8e3ceb` |
