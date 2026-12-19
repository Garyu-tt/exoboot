# S34 native06 candidate: PF continuation comparison

Base Exoboot commit: `668059b`. Candidate script:
`tools/p1/launch_stock_compressed_s34.sh`.

## Current state

This is an offline prepared candidate. No equipment command, transfer, mount,
launch, input event or capture signal was issued in this lane. The four native06
pins now bind the build owner's completed `audit-v3`:

- `RUNTIME_SHA=4c65312c115d0bdb65d4b6386d306d445dd9a66af54786e7682488037737476d`
- `MANIFEST_SHA=9bd016b62b760df8e7e7a035e48e91888d6c933617f0c26070929844c80d1437`
- `SUMS_SHA=6b5f7cff9587d20fe76fdc5e2c52cc5e79652cd899431445c146330424b1a098`
- `TRANSFER_ALLOCATION_BYTES=20217856`

A shared pure pin check rejects unresolved/malformed digests and nonpositive
or above-32-MiB transfer allocations. Every mode except `plan` invokes it before
host access; input and final capacity checks repeat it. `native06-pins.json`
records the artifact/source seals and links the build and physical CPU receipts.
The transfer allocation is 6,877,184 archive bytes rounded to pages + 9,146,368
rounded extracted regular-member bytes + the existing 4,194,304-byte control/work
allowance. It leaves 13,336,576 bytes within the unchanged 32 MiB envelope.
`RUNTIME_SHA` is the 602,536-byte runner's digest, not the archive digest.

## Observed predecessor and retained inputs

The candidate binds S33's observed raw status **3**, end
**2026-12-18T22:41:42Z**, PID **20200**, starttime **8209942**, and unchanged boot
ID **6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6**. The predecessor guard still verifies
the matching records and refuses an existing/reused PID.

Root reported S33 completed its original kernel checks and announced `Run /init`,
then stopped at `__put_user_8` with a page fault after 2,211,316,985 retired
instructions and 4416.775373679 elapsed seconds. That report does not establish
a completed userspace start or KDE. Full S33 sample/COW preservation belongs to
root/repo_state; this candidate does not delete or reuse those artifacts.

Original kernel, expanded original initrd, read-only compressed root/base,
root UUID, command line, input devices and dependency seals retain the prior
accepted values. The new sample remains `sample-34` with a fresh separate
128 MiB COW mount/file; pre-existing sample or COW paths still refuse.

## Execution and memory bounds

The first physical PF-fix comparison retains the **retired-instruction clock**.
The runner argv contains no `--clock-host-monotonic`; existing `--rtc-host`
continues to seed the RTC and does not select that clock mode.

Only the wall watchdog increases from 7200 to **14400 seconds**. S33 already
spent about 73.6 minutes reaching its init execution attempt, leaving only
about 46.4 minutes under the old two-hour wall cap. This extension preserves
finite bounds and makes no boot-speed claim:

| Item | Candidate bound |
| --- | ---: |
| Retired instructions | 8,000,000,000 |
| Runner calls | 1,100,000 |
| Watchdog grace after TERM | 5 s |
| Guest RAM | 1536 MiB |
| Fresh COW, including metadata | 128 MiB |
| Backend reserve | 8 MiB |
| Startup runtime / steady runtime | 280 / 24 MiB |
| GPU shadow | 256 MiB |
| Host reserve | 128 MiB |
| Capture reserve, including when disabled | 8 MiB |
| Additional prestage runtime allowance | 32 MiB |

The admission function, CMA exclusion, base-residency identity checks and
prestage/poststage thresholds are retained. Both capture choices therefore use
168 MiB host/extra reservation before transfer and 136 MiB after staging, on
top of their unchanged guest/COW/backend/runtime accounting.

Other sampling bounds remain unchanged, including the 242-entry resource
observer at 30-second intervals. It may finish before a full four-hour run;
runtime progress/final logs continue independently.

## Capture and native05 decision

`--capture-once` remains optional. It configures a private capture directory
and records the selection; it never sends SIGUSR2. No automatic desktop
readiness inference or capture trigger was added. Root retains ownership of
any later capture after independently observed Plasma readiness.

Root reported the native05 reciprocal CPU control passed physically at
2026-12-18T22:56:04Z: 59,160 API, 23,664 guest and 72 fault cases. That narrowly
qualifies the control, not a Linux boot. Native04 and native05 contain exactly
the same 973-byte `deliver_page_fault` function, SHA256
`b63544bb9f007eeac8cace9ba17b9cd847d8f96f15f47b47c44a09c40a8806b8`,
including the active-context refusal. The exact local/published commit mapping
is in `native04-native05-pf-source.json`. Native05 therefore does not include
the PF continuation repair; another full native05 boot was not selected.
Native06 is the next candidate with that repair and bounded final-fault context.

Root's archived native06 PF control passed physically at
**2026-12-18T23:23:19Z**, raw status 0, both reference/native markers exactly
once, empty stderr and nice19. The receipt is
[`physical-evidence-01.json`](../p1-native06-physical-control/physical-evidence-01.json)
from root Exoboot `7913a93`; its exact hash and preserved archive seal are in
`native06-pins.json`. Its binary hash agrees with the full build audit. This is
the targeted continuation control, not a stock userspace or KDE result.

## Offline validation and next ownership

`python3 -B tests/stock_s34_plan.py` passed **38 controls** again with the resolved
production pins; the test source is unchanged. They exercise the
actual extracted pin/predecessor/capacity functions on synthetic records:
all unresolved pins, digest/allocation boundaries, exact observed predecessor
and mismatch/live-PID refusals, both capture choices, exact/one-KiB-below
admission boundaries, and preserved clock/guest/COW/instruction/call settings.
Only `plan` is executed from the whole launcher. No physical ownership,
mount, actual available-memory or new runtime qualification is claimed.

`offline-controls.json` seals the launcher and test. The synthetic 24 MiB
transfer amount is explicitly test input; it is not an estimate or pin for the
native06 package. Root owns physical prestage admission and every eventual
physical action. No available-memory figure or offload credit is assumed here.

## Independent review

The SSE lane independently reviewed the launcher delta `668059b..ee27ef0`
and found no concrete blocker: early unresolved-pin refusal, exact predecessor,
retired clock, finite limits and capture/admission behavior remain consistent.
It did not rerun a control or access equipment.

This lane read the native05 archive verifier and compact receipt introduced in
root Exoboot `e2f7a15`, without extracting the archive again. The verifier source
SHA256 is `143c5972da7890f5031cadb554f04c0c5bf9eec15908330563299499ddced7c5`;
the receipt SHA256 is
`97d430742b87d76690e8edc52dd28219b9496066bd89f41bce5bb52861cef329`.
No concrete defect was found in its sealed archive, bounded ordinary-member,
complete source-inventory, fsync/readback, closed-S33 and outcome checks. This is
a source/receipt review, not a second archive verification. Its recorded
49 regular files / 2,319,833 payload bytes establish the preserved CPU-control
evidence scope; it makes no guest-boot or KDE qualification claim.

The separate native06 PF-control pin delta `d55749e..34af953` was also reviewed:
only the introductory comment, binary size 992,336 and SHA256
`18fa595cb78b014183ad7f7c635a12f7f2ef60bd5a9b541a9aa8172b65ce0a35`
changed. No guard or execution logic changed. That single CPU-test binary does
not supply any of the four full-runtime S34 pins.
