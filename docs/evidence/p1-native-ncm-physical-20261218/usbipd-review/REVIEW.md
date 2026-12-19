# Independent USBIP transport review — 18 December 2026

## Reviewed final identities and checkpoint

- Transport helper: `3b935a7b7ab7bb106616d48d1d70ff26ef9461b2c7a05140f92fbad7a21c1491`.
- Unified serial capture: `ef420c50a3ab976d079f577e66008a8dc9d5e8a9e34c59fcfe6ff9a9b08b4316`.

No additional blocking defect was found for read-only staging/preparation and
one explicitly scoped diagnostic attempt under the root operator's sole USB
ownership. This is source/control-flow review, not physical USBIP qualification.
Only the root operator may bind, attach, configure interfaces or handle ACM.

## Findings addressed

Initial source review identified that restoration required the original BusId
before it could use its already proven GUID, that final state observation could
cross the retention deadline, and that stopping the original capture had no
automatic serial-owner recovery path. The revised helper resolves the owned
device for restoration by exact instance/GUID, rechecks monotonic time just
before retention, and starts a separately identified recovery capture with a
fresh challenge and exact expected boot response.

An independent control on intermediate source `2ac883d96b00a51ceb7c9b945a1d031721881cb35a058d73babafdd229f98b0b`
then reproduced a successful bind followed by a transient state-query failure:
ownership had not yet been recorded, so restoration correctly refused unknown
GUID adoption but left the device forced/shared. The final source retries only
the post-successful-bind observation, at most three times. It never repeats
the bind and does not retry a valid mismatching identity as if it were an I/O
failure. `revised-review-result.json` preserves the intermediate failure;
`final-review-result.json` preserves the fixed behavior.

All three post-bind observations failing remains an explicitly refused unknown
ownership state. The guard does not guess another operation's GUID or promise
hardware recovery in that condition. This limit must not be described as a
guaranteed restoration under every possible OS/tool failure.

## Independent controls

`review_controls.py` imports the exact final helper and executes its actual
transaction/restoration logic with fake usbipd state/commands and a virtual
clock, writing real temporary evidence files. It invokes no subprocess and
opens no USB/serial device. All six controls pass:

1. A proven GUID remains usable when the device BusId is null.
2. A final state result crossing TTL cannot retain; it restores instead.
3. Failure after the original capture stops but before bind invokes recovery.
4. A transient post-bind observation failure retries only reads, with one bind.
5. Unknown GUIDs are never adopted or unbound.
6. A replacement GUID is rejected before mutation.

`capture_proof_controls.py` exercises the actual `restore_acm` proof parser
with fake process creation and temporary status/RX files. All five controls
pass: a correctly shaped fresh marker plus expected boot is accepted; command
echo alone, a different boot, a different serial and a changed capture-script
hash are rejected. The fake positive response is not represented as a real
serial exchange.

Manual capture review confirms exact VID/PID/serial selection, ambiguity
refusal, explicit Linux exclusive open/TIOCEXCL, bounded reads/queued command
length, intent-before-write receipts, no automatic partial-write replay, and
normal closure before the stopped state. Windows/WSL driver behavior and the
availability of pyserial in each actual interpreter remain physical setup
conditions for the operator's separate trial.

## Separately verified native NCM hardware evidence

`ncm-physical-verification.json` independently checks the root operator's
59,283-byte archive `c55751e20d4328b0555efb19f3640ebf3e27c4fc0f64cf03d2dfdae00d4a87ab`:
34 original/recovery seal entries pass; the legacy attempt is `rolled-back`
with `verified-acm-only` and exact original inventory; the fresh attempt is
`retained` with helper `62e59a...`, unchanged original inventory, actual
`/dev/ttyGS0` confirmation, the saved nonce and the matching 6,496-byte Windows
receipt digest `4f3b67999dcb1beb4decd68b174be8d11adb2ada027b203bd8f2591ecafcb83b`.
That proves the captured guarded enumeration/recovery/retention outcomes. It
does not prove IP connectivity or data transfer; the root operator separately
reported the actual NCM data-plane failure and is investigating the native
Linux 4.9/Windows NDP interaction.

The original helper/capture source files in the root worktree were not modified
by this reviewer. The preserved `guarded_usbipd_before.py` is the intermediate
2ac883d snapshot, not the initial a291217 source; `guarded_usbipd_final.py` and
`serial_capture_final.py` are the exact final copies reviewed here.
