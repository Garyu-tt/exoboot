# G09 closure checks for a completed local archive

The three Python files cover the Native17 installed1280 diagnostic and
its original G02 initramfs. They contain no live G09 binding, assumed
end time, observation count, expected stop or capture result. The checker
only reads local files. It never contacts an endpoint or a running session.

## Public synthetic test

Run this in the separate closure directory. Set LOCAL_SCRATCH to an
existing directory for disposable test data. From the standalone layout
use the following paths.

~~~sh
python3 -B exercise_g09_closed.py --source ../g09-prep/public \
  --evidence ../../exoboot/docs/evidence --workdir "$LOCAL_SCRATCH"
python3 -BO exercise_g09_closed.py --source ../g09-prep/public \
  --evidence ../../exoboot/docs/evidence --workdir "$LOCAL_SCRATCH"
~~~

When these three files are beside the public G09 source templates in the
evidence tree, both source options can be omitted. The harness verifies the
sealer, source template, four fixture inputs, G04 parser and statistics
helper. It substitutes three synthetic hashes only in its temporary copy.
The test cases use an artificial process and artificial dates in 2100.
No frozen runtime, local archive, observer code or frame is needed.

All 23 tests must run without a skip. They include altered metadata and
owner fields, missing receipts, impossible ranges, a last sample sharing
a runner call with the final statistics, an unsupported instruction,
a fault window, budget and signal exits, authenticated client dispatch,
a request consumed during the final reset, and capture failures at
readback and file publication. They test the CLI's externally held
digest and bounded failure output.

## Inputs for a later independent review

Use a previously frozen G09 reader with its verified source and binary
contract. Place verify_g09_closed.py beside that reader. Check the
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
| binding_sha256 | Checked canonical G09 binding as emitted by the reader binder |
| observer_identity_sha256 | Independently checked observer identity.json bytes |
| runner_start_stat_sha256 | Original start record from the binder, required on both sides of every observation |
| ordered_pairs | Chronologically ordered list of basename and two digest triples |

Build a new input file from these retained values. Rehashing an
untrusted archive alone cannot establish provenance.

~~~python
import hashlib
import json
from verify_g09_closed import pins_from_public_index

pins = pins_from_public_index(
    config_sha256, ordered_pairs, binding_sha256=binding_sha256,
    observer_identity_sha256=observer_identity_sha256,
    runner_start_stat_sha256=runner_start_stat_sha256)
data = (json.dumps(pins, sort_keys=True, indent=2) + "\n").encode("ascii")
with open(new_pin_file, "xb") as out:
    out.write(data)
print(hashlib.sha256(data).hexdigest())
~~~

The input schema is g09-closure-inputs-v1. The chain hashes the ordered
concatenation of each ASCII basename and the two binary digests. The frozen
reader checks the exact build, launcher, argument vector, boot, port, PID
and tick constraints. The proof configuration seals the supervisor as well.
The closure reader checks every runner start record against that supervisor
and start tick. Observer identity enrollment and code verification must
have been completed separately during the initial reader binding.

~~~sh
python3 -B verify_g09_closed.py "$LOCAL_COMPLETED_ARCHIVE" \
  --config "$SEALED_CONFIG" --closure-pins "$INPUT_FILE" \
  --closure-pins-sha256 "$INPUT_SHA256"
~~~

Every stored log must match a monotonic prefix of its final bytes. A
recorded GET total also bounds the next HEAD from below, even when only
the shorter HEAD prefix was stored. Under the G08 launcher ordering,
end.utc follows the runner wait. Once visible, the serial and runner logs
must equal their final contents. Memory sampling can finish separately.
The final three receipts require exact bytes and matching rereads. The
sampler PID itself and process liveness are outside these records.

| Exit | Result |
| --- | --- |
| 0 | Terminal checkpoint and full replay stop verified, including process status 3 |
| 2 | Evidence rejected, incomplete or outside the supported grammar |
| 3 | Terminal receipts verified without a verified replay stop |

The metadata report schema is p1-g09-closure-v1. A verified stop can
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
request. Separate client interval and collection checks establish the
time ordering and the file receipts. The closure report always leaves
capture_artifacts_verified, guest_3d_verified, panel_verified and
kde_verified false. It emits no guest text, raw code bytes or secret
material. No claim follows about an image, the physical panel, a full
desktop or accelerated guest rendering.
