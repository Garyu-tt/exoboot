# G11 Xorg ready and authenticated display query on Hoag

On 21 December 2026 the stock X server reported display 0 and the
authenticated xdpyinfo query returned 0 on VT 2. The diagnostic
dispatched the xmessage supervisor. That response alone cannot establish
a window, the contents of the next resource, panel orientation or a
client renderer.

## From dispatch to READY

[The dispatch snapshot](G11-DISPATCH-1050.md) preceded the cursor on
resource 5 and a new 1280 by 720 primary on resource 4. The new primary
import recorded format 1 and flags 0. Scanout 16,065 and flush 16,066
both reported matching producer and consumer, with a nonzero cursor.
These events determined when to ask for status. They were never treated
as the guest response.

An initial receipt read failed on the laptop. The original host reply
was recovered without sending the command again. Its time check had
expired before the host could deliver a status payload. A fresh check
verified an unchanged serial digest, no corresponding status reservation,
the process identity and the two expected FIFO descriptors. Only one
status payload entered the guest. The full response passed the original
G11 reader, including the display number, READY, end and prompt.

| Observation, UTC | Snapshot SHA-256 |
| --- | --- |
| Cursor on earlier primary, 11:36:05.683210 | `5a702f57c64f731319c1e750b6bb5e27f5d596fcc1a7161a75677b01f1f4fe0b` |
| READY, 11:42:11.326518 | `2f61f7072a59b2b7e9c2b7288c34b6f6401e281941342d86c1063f42ad065d41` |
| Client response, 12:26:54.068683 | `bcc1073816aa4e25c091010641a17d2e22fb27c8a72f6d33b7815761cca7ae2f` |
| Independent boundary, 12:26:56.207636 | `7b0d9f18d1acf39506f7207793b44898255c3023ea8478d79a4a65ad6c5c5bf9` |

## Independent interval

The client command was delivered once. During the wait a laptop power
transition interrupted the USB connection. The old receiver exited.
Its entire transmitted stream and all fourteen receipts were checked.
A single new receiver on the same USB device found the same console boot,
runner, supervisor, argument vector, five guest deliveries and presenter
state. The host serial digest matched the retained READY prefix extended
by the complete 576-byte command echo after normalization and the six
manifest responses. Their combined wire length was 760 bytes.

The [separately frozen echo reader](echo/) checked three non-overlapping
snapshots against the original manifest configuration. Before the
client and again in a separate observation following the response, the
frame, producer and last resource producer were exactly 16,066, with
16,063 resource presentations. The 77,615-byte serial prefix matched
in both post-client observations. The same producer was rechecked with
the live owner before requesting the next resource. The signal receipt
reported status zero. A successful signal leaves readback unproven.

| Private record | SHA-256 |
| --- | --- |
| READY interval stdout | `2104033f7799a38809ac43c1b537f952c51d55d86a4f0e720ace6e854947557f` |
| Boundary interval stdout | `395edb7e3eb3aad2b2ed41cdbf29bad53777ffa35d8287d7fdeb3a8849e61c22` |
| Post-client serial | `e77d27274edefbc2a46c123d24364db8c9de02a61ba2ce954df569d801cc8eac` |
| Post-client boundary runner | `8b3938ff11cd9166a2f7e986ae411c7737ebb3d026f58ac5b1d364b5f22f1de3` |

The READY prefix ended with 1,287 complete pairs, 10,301,077,618
instructions and 1,348,118 calls. The boundary reached 1,455 pairs,
11,645,752,535 instructions and 1,518,035 calls. This left 354,247,465
instructions below the fixed ceiling. The [previous post-client interval](../p1-g10-native18-physical-20261221/intervals/)
included 336,142,145 to 344,147,679 instructions before its first
resource flush. The guest workload and timing can change across runs.

## Recheck with the private archive

Use the derived reader directory and the original manifest checkpoint.
The baseline report is the first invocation below. Keep the same snapshot
order in all later collection checks. The command never connects to a
device. The 40 synthetic echo, interval and closure tests passed on Linux
in both Python modes with the exact setup literal.

```sh
cd "$DERIVED/reader"
set -- --config "$CONFIG" --config-sha256 2b42a3f4c1103debd004f40f3f91c61ffe18eb2a30475ea99b4d1064696e019e
python3 -B verify_g11_client_interval.py "$@" "$READY"
python3 -B verify_g11_client_interval.py "$@" "$READY" "$CLIENTS" "$BOUNDARY"
```
