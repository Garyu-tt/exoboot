# G10 closure checks for a completed local archive

The three Python files cover the Native18 installed1280 diagnostic and
its original G02 initramfs. They contain no live G10 binding, assumed
end time, observation count, expected stop or capture result. The checker
only reads local files. Its synthetic tests use a disposable reader.
The virtual route requires the exact 779-byte argument digest
e934119d1462ff0e4f7a541caae6317910136855302267ab070fb413770d3264.
The view record must immediately precede the hardware open record with
native 720×1280, guest 1280×720, rotation 0 and vertical reflection enabled.
The pinned backend grammar checks host identity, EGL contexts, capture PID
and the VirGL attachment. An older 90-degree record or a wide view without
reflection fails this route. It never contacts an endpoint or a running session.

## Public synthetic test

Run this in the separate closure directory. Set LOCAL_SCRATCH to an
existing directory for disposable test data. From the standalone layout
supply G10_SOURCE for the generated source directory, G10_TESTS for the
public reader fixtures and EXOBOOT_ROOT for the public checkout.

~~~sh
python3 -B exercise_g10_closed.py --source "$G10_SOURCE" --fixtures "$G10_TESTS" \
  --evidence "$EXOBOOT_ROOT/docs/evidence" --workdir "$LOCAL_SCRATCH"
python3 -BO exercise_g10_closed.py --source "$G10_SOURCE" --fixtures "$G10_TESTS" \
  --evidence "$EXOBOOT_ROOT/docs/evidence" --workdir "$LOCAL_SCRATCH"
~~~

When these three files are beside the public G10 source templates in the
evidence tree, the source, fixture and evidence options can be omitted. The harness verifies the
sealer, source template, four fixture inputs, G04 parser and statistics
helper. It substitutes three synthetic hashes only in its temporary copy.
The test cases use an artificial process and artificial dates in 2100.
No frozen runtime, local archive, observer code or frame is needed.

All 30 tests must run without a skip. They include altered metadata and
owner fields, missing receipts, impossible ranges, a last sample sharing
a runner call with the final statistics, an unsupported instruction,
a fault window, budget and signal exits, authenticated client dispatch,
a request consumed during the final reset, and capture failures at
readback and file publication. They test the CLI's externally held
digest and bounded failure output. Additional cases include a virtual
mode mismatch, partial capture inputs, a valid receipt from another log,
mutations to the published files or their rereads, a changed review and
a signal after a separately verified capture.

## Inputs for a later independent review

Use a previously frozen G10 reader with its verified source and binary
contract. Place verify_g10_closed.py beside that reader. Check the
verifier and reader hashes independently before importing either file.
Preserve access to the pinned G04 capture parser and the pinned
p1-guest-3d-interval-20261220/check_submits.py under the evidence root.
Use the latest sealed proof configuration covering all retained milestones.

Preserve four independent SHA-256 values and an ordered inventory. Each
inventory entry is the exact proof directory basename, the snapshot.json
digest and the requests.json digest. Include every proof directory,
including partial terminal observations through the complete checkpoint.
Keep the independent records separate from the archive under review.

| Input | Meaning |
| --- | --- |
| config_sha256 | Exact bytes of the last sealed proof configuration |
| binding_sha256 | Checked canonical G10 binding as emitted by the reader binder |
| observer_identity_sha256 | Independently checked observer identity.json bytes |
| runner_start_stat_sha256 | Original start record from the binder, required on both sides of every observation |
| ordered_pairs | Chronologically ordered list of basename and two digest triples |

Build a new input file from these retained values. Rehashing an
untrusted archive alone cannot establish provenance.

~~~python
import hashlib
import json
from verify_g10_closed import pins_from_public_index

pins = pins_from_public_index(
    config_sha256, ordered_pairs, binding_sha256=binding_sha256,
    observer_identity_sha256=observer_identity_sha256,
    runner_start_stat_sha256=runner_start_stat_sha256)
data = (json.dumps(pins, sort_keys=True, indent=2) + "\n").encode("ascii")
with open(new_pin_file, "xb") as out:
    out.write(data)
print(hashlib.sha256(data).hexdigest())
~~~

The input schema is g10-closure-inputs-v1. The chain hashes the ordered
concatenation of each ASCII basename and the two binary digests. The frozen
reader checks the exact build, launcher, argument vector, boot, port, PID
and tick constraints. The proof configuration seals the supervisor as well.
The closure reader checks every runner start record against that supervisor
and start tick. Observer identity enrollment and code verification must
have been completed separately during the initial reader binding.

~~~sh
python3 -B verify_g10_closed.py "$LOCAL_COMPLETED_ARCHIVE" \
  --config "$SEALED_CONFIG" --closure-pins "$INPUT_FILE" \
  --closure-pins-sha256 "$INPUT_SHA256"
~~~

Every stored log must match a monotonic prefix of its final bytes. A
recorded GET total also bounds the next HEAD from below, even when only
the shorter HEAD prefix was stored. Under the G10 launcher ordering,
end.utc follows the runner wait. Once visible, the serial and runner logs
must equal their final contents. Memory sampling can finish separately.
The final three receipts require exact bytes and matching rereads. The
sampler PID itself and process liveness are outside these records.

| Exit | Result |
| --- | --- |
| 0 | Terminal checkpoint and full replay stop verified, including process status 3 |
| 2 | Evidence rejected, incomplete or outside the supported grammar |
| 3 | Terminal receipts verified without a verified replay stop |

The metadata report schema is p1-g10-closure-v1. A verified stop can
still indicate a guest fault. The report distinguishes the shell exit
from the engine status, checks the final accounting and stop record, and
requires balanced GPU teardown, presenter closure, read-only disk counters
and the synchronization trailer. With a signal exit and only a partial
runner log, the runner field is null. A signal alone proves no capture.

## Capture interpretation

The native presenter checks a pending signal at the start of present().
Only a resource scanout or flush triggers readback. A cursor swap or the
final reset can therefore consume a request without producing an image.
The presenter logs a failed capture with code 125 on close if the capture
is still waiting or armed. Both outcomes can coexist with a successful
presenter close. A readback error is logged before the resource swap.
File publication follows a successful swap and its readback row.

| runner.capture_outcome | Required log evidence |
| --- | --- |
| no_request_logged | No request record and closed_without_resource code 125 |
| request_without_resource | Request recorded, later swap, no readback and code 125 on close |
| request_clock_failed | Failed request clock before arming |
| readback_gl_failed | Failed readback followed by a resource swap with readback=0 |
| publication_failed | Resource readback followed by a publication failure |
| completion_logged | Matched readback, frame, resource, producer and consumer in the completion row |

The checker requires an authenticated client transcript for an observed
request. Without separately supplied collection evidence, a matching
completion row still leaves capture_artifacts_verified false.

## Optional capture evidence

Use an independently sealed JSON result from the frozen G10
check_collection.py with the four retained ready, clients, boundary and
resource observations. It must come from the same configuration and
the same history as the closure. Preserve its exact stdout bytes, the
hash held outside the archive, the collected directory and the original
five-digest publication record. Supply all four additional inputs together.

~~~sh
python3 -B verify_g10_closed.py "$LOCAL_COMPLETED_ARCHIVE" \
  --config "$SEALED_CONFIG" --closure-pins "$INPUT_FILE" \
  --closure-pins-sha256 "$INPUT_SHA256" \
  --collected "$COLLECTED" --publication "$PUBLICATION" \
  --review "$CHECKED_REVIEW" --review-sha256 "$REVIEW_SHA256"
~~~

The closure checker resolves the four selected observations within its
own ordered archive and checks their individual hashes. It reruns the
sealed interval and collection checks, compares the complete typed JSON
result and requires both collected logs to be exact prefixes of the
terminal files. This catches independently valid but unrelated receipts.
The collection validator checks the virtual frame schema, source import,
flags and bounds, including nonzero origins for a 1280×720 crop. For a
verified replay stop it also matches frame, resource, producer, consumer
and request boundary against the terminal replay. A prior verified
collection can survive a later signal exit, for which the verifier
still returns exit 3 and leaves the full runner report null.

An accepted join includes review, receipt, validation, publication,
pixel and checkpoint digests. The same review digest can bind the
separate G10 display and marker checks. No pixel or glyph analysis runs
here. Visual content, the physical panel, guest 3D and KDE remain
unverified by this checker. It emits no guest text, raw code bytes,
guest credentials or local paths.
