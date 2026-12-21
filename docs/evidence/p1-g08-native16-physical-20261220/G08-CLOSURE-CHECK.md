# Offline G08 closure verification

This is a checker and a synthetic test suite. No physical terminal status,
timestamp, instruction pointer, capture, or observation count is assumed.
The verifier has no collection or process-control functions.

## Synthetic tests

Place the three Python files with the public G08 source templates and run
the following command. An isolated copy uses synthetic build and launcher
digests and an artificial start record. It only reads public source files
and writes temporary fixtures. For a separate directory, pass the location
of the G08 public templates with `--source`.

```sh
python3 -B exercise_g08_closed.py --workdir "$LOCAL_SCRATCH"
```

Twelve local tests cover positive and negative paths. They include an exit
by signal, a call budget, a progress and final sample on one runner call,
an unsupported instruction, a fault window, authenticated dispatch with
capture, an unused capture, end-only and two-file transitions, publication
order, altered owners, invalid counts and contradictory request records.
Every end time, program counter, terminal event and capture in those fixtures
is test data. The suite does not establish a physical result.

## Independent inputs after closure

For archive replay, place verify_g08_closed.py alongside the **frozen**
G08 reader and its pinned modules. The sibling G04 frame parser and
the statistics source in p1-guest-3d-interval-20261220 are also required.
Use the latest sealed local proof configuration, such as the manifests
anchor when available. Preserve its file SHA-256 separately. The closure
checker requires the original G08 start at 2026-12-20T14:42:49Z, runner
14339 at tick 23058555, supervisor 13241 and the same boot. The expected
runner-start.stat digest is
`1b0b2e9742104bf16596572bcd32984ffa11d139cc0e96e60da0e52a4440b6b3`.
Memory rows identify the runner. They cannot establish that the sampling
process itself had PID 14346.

Retain an **independent**, ordered list of triples containing each proof
directory basename, the snapshot.json SHA-256 and the requests.json SHA-256.
All rows through the final complete checkpoint are required, including
any incomplete terminal observations. Generate the input object in Python
from those triples and the independently held configuration digest.

```python
import hashlib
import json
from verify_g08_closed import pins_from_public_index

pins = pins_from_public_index(config_sha256, ordered_pairs)
data = (json.dumps(pins, sort_keys=True, indent=2) + "\n").encode("ascii")
with open(new_pin_file, "xb") as out:
    out.write(data)
print(hashlib.sha256(data).hexdigest())
```

The chain hashes the ordered concatenation of each ASCII basename and both
binary digests. The terminal snapshot itself binds the lengths and digests
of all three logs and all three receipts. Rehashing an untrusted replacement
cannot establish provenance. Keep the externally retained digest of the
pin file for the next command.

```sh
python3 -B verify_g08_closed.py "$LOCAL_COMPLETED_ARCHIVE" --config "$SEALED_CONFIG" \
  --closure-pins "$INPUT_FILE" --closure-pins-sha256 "$INPUT_SHA256"
```

The checker verifies every recorded range and every before/after owner,
all log prefixes, retained anchors, file inventories, UTC order and the
three terminal file rereads. Neither constant-length prefixes nor a partial
line in an intermediate append-only observation imply a new runtime sample.
The report lists any incomplete receipt sets separately.

| Exit | Interpretation |
|---|---|
| 0 | All archive checks passed and process status 3 agrees with a complete replay stop |
| 2 | Evidence is unbound, inconsistent, incomplete or outside the supported grammar |
| 3 | The terminal receipts passed but the exit was not a verified replay stop |

Process exit 3 is the runner's ordinary reporting path for several distinct
guest stops. Require the exact final runtime and cache pair, matching stop
reason, RIP, instruction and call counts, applicable fingerprint and fault
records, GPU and presenter teardown, read-only disk counters and final
synchronization count. A non-3 process exit cannot receive a verified replay
verdict. The checker does not attest physical provenance or the absence of
outside intervention.

The capture state machine distinguishes an unfulfilled request, no request,
and completion in the log. It emits no raw diagnostic lines, code bytes,
authentication material, file paths or guest text. Completion alone cannot
verify image contents, hardware output, a desktop or guest 3D. Independently
replay check_collection.py and the coordinate check before any image claim.
