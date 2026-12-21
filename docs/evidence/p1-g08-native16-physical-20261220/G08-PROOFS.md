# Offline G08 reader

The source template refuses replay. This package reads local files only. It
does not start an observer, send input or establish a live identity. No G08
observation is included.

## Preparation

Run the disposable synthetic suite from this directory. The two options
locate the three G08 control modules and the public G04 frame parser. Both
are optional in a combined source tree under the evidence directory.

```sh
python3 -B exercise_g08_reader.py --controls ../../perf/g08-controls \
  --evidence ../../exoboot/docs/evidence
```

In a separate copy of `reader-sources.template.json`, fill
`native16_sha256` and `launcher_sha256` using the independently qualified
binary and exact launcher bytes. Check the observer, 773-byte NUL-separated
argv and twelve source hashes against independent input records. Keep LF
bytes unchanged. Pin the completed JSON externally as `CONTRACT_SHA`.
Do not populate the contract from an unverified archive.

```sh
python3 -B seal_g08_reader.py --controls "$CONTROL_SOURCES" \
  --contract "$CONTRACT" --contract-sha256 "$CONTRACT_SHA" --output "$NEW_READER"
```

Use a new private destination. The sealer writes twelve Python sources
and prints a receipt. Only `verify_physical_g08.py` changes. It pins the
other eleven modules before importing the evidence parsers. Retain the
receipt and independently check the final reader hash before use. For
replay, place the frozen set together beside the G04 evidence directory,
or in a directory whose parent or grandparent contains `exoboot/docs/evidence`.
The sibling G04 parser must match its separate pin. Keep templates and
the sealer separate from the frozen files.

## Binding and replay

Use one path namespace and canonical, disjoint directories. The local
observation-loop-01 must have its original identity.json, observer.py and
launch.json. Independently retain the exact binding, identity, first
nonterminal snapshot and runner-start.stat hashes. The binder checks
both copies of the start record. Use an initial prefix containing the
guest release, complete boot header and at least one runtime sample.

```sh
cd "$NEW_READER"
python3 -B bind_g08_reader.py --private "$PRIVATE" --observations "$OBS" \
  --binding "$BINDING" --binding-sha256 "$BINDING_SHA" --supervisor-pid "$SUPERVISOR" \
  --identity-sha256 "$IDENTITY_SHA" --initial "$FIRST_NAME" \
  --initial-sha256 "$FIRST_SHA" --stat-sha256 "$STAT_SHA"
PINS="$PRIVATE/reader.pins.json"
python3 -B verify_physical_g08.py --pins "$PINS" --pins-sha256 "$READER_SHA" \
  "$PHASE" "$PROOF_NAME" "$SNAPSHOT_SHA" "$MODE"
python3 -B g08_timeline_02.py --pins "$PINS" --pins-sha256 "$READER_SHA" \
  --config-sha256 "$SHA04" "$PROOF_NAME" "$SNAPSHOT_SHA"
```

Record `reader_pins_sha256` as `READER_SHA` after exclusive creation of
reader.pins.json and proof-00.json. Use `check` for any phase. In order,
the supported phases are early, prompt, started, readiness, setup,
manifests, dispatch, pending and ready. Only prompt, started, readiness
and manifests accept `seal`, recording anchors 01 through 04. Started
and manifests may be missed during short windows. The complete timeline
requires the manifests anchor and its independent file hash `SHA04`.
Choose a nonterminal endpoint with closed statistics groups and at least
two memory samples. The checker requires both start ticks above 21737811,
start UTC after 2026-12-20T13:51:36Z, port 26416, the G07 terminal pin
and the original read-only installed1280 G02 route without COW.

## Client interval and export

```sh
python3 -B verify_g08_client_interval.py --config "$CONFIG" --config-sha256 "$CONFIG_SHA" \
  "$READY" "$CLIENTS" "$BOUNDARY" "$RESOURCE"
python3 -B check_collection.py --config "$CONFIG" --config-sha256 "$CONFIG_SHA" \
  "$READY" "$CLIENTS" "$BOUNDARY" "$RESOURCE" --collected "$COLLECTED" --publication "$SIX_LINES"
```

Use the last sealed manifests or readiness configuration. The first
command also accepts an initial segment of the four snapshot paths.
Require a distinct boundary **after** authenticated client dispatch,
then a newer resource swap. The second command replays the one-shot
collection, receipt, source hashes and accounting through the completion
row. Later terminal records are outside that interval. None of these
checks prove xmessage execution, image content, physical panel output
or guest 3D. Keep observations and collected files private.
