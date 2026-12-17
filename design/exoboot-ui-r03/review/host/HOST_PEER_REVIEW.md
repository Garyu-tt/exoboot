# R03 host interface import — independent peer review

Date: 2026-12-17. Reviewer: native-ui agent. Verdict: **PASS_SOURCE_REVIEW** after closure of one identified sequence-handling defect. This report does not claim test execution, a firmware implementation, or physical-device acceptance.

## Exact final snapshot

- `host-source-freeze.json`: SHA-256 `50c4c8b277f77de435c2faac08fec47d6c9638fc071ec5746039e8ef07cb0e38`.
- All nine source/test files matched the final manifest's sizes and SHA-256 values.
- `tools/exoboot/meapi_admin.py`: `b7675b512923912c583af140917fa1b1b65e0a74edf933ccaf714e99832f109f`.
- `tests/test_meapi_interface_lifecycle.py`: `a094996ec0bcab705e76d19baab18832225c840d917a96fda10dd6300cc6bc1b`.

The source review covered the imported broker, Client method, HTTP boundary, session lifecycle, KVM scheduling, read-only browser wire codec, and the three targeted test modules. The approved static allowlist addition for `/interface-theme.js` is included in the frozen HTTP source.

## Closed finding: optional PROBE and transport sequence

The inspected current firmware `meapi_mux_ingest()` increments its expected sequence after admission. The subsequent dispatch returns BAD_REQUEST for the unsupported signed MA_INTERFACE envelope; DENIED is also a post-admission reply. These failures consume the sequence and therefore permit the next signed request. An invalid optional application receipt inside a valid transport response also does not undo the consumed sequence.

The original imported Client converted every CommandRejected into an optional InterfaceUnavailable. That was unsafe for ML_FULL: the mux can return FULL before admission without consuming the sequence, so continuing the same Client could advance its sequence past the firmware expectation.

The author corrected this narrow path, and the reviewer reread it independently. Only DENIED=2 and BAD_REQUEST=3 remain optional fallbacks. FULL and unknown statuses mark the Client failed and propagate to the existing terminal session boundary. No command is replayed and the failed Client cannot issue a later request.

The final synthetic regression source explicitly invokes the real Client's signed `info()` with sequence 3 after unsupported, malformed, and DENIED probe responses. The FULL/unknown cases require no frame, a failed Client, and a blocked subsequent `info()` without another exchange. These assertions were reviewed as source; they were not executed by this reviewer.

## Other inspected boundaries

- HTTP checks exact Host and Origin, canonical bounded Content-Length and gateway epoch, immutable request framing, and the six permitted interface commands. It does not expose arbitrary management signing.
- The existing worker remains the sole USB owner. HTTP queues immutable deliveries, and service dispatch verifies both the Client instance and owner thread.
- The bounded queue admits under its epoch lock, rejects stale intent, expires unsent work, and retains unknown outcomes for ambiguous dispatched mutations. Late completion cannot overwrite an already finished delivery; no mutation is automatically retried.
- Broker locks are released before USB I/O. No reverse Broker-to-Session/View locking path was found; the inspected Session/View/Power ordering did not form a lock cycle.
- The interface uses the existing Client sequence and is serviced between KVM chunks and pacing waits. Unsupported optional capability does not advertise readiness or manufacture telemetry.

No further source blocker was found in the reviewed scope. The reviewer changed no product/firmware source and ran no Python regression, C/C++ build, Windows application, or physical-device command. Any actual execution results belong to the separate author/root validation receipts.
