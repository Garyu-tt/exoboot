# Offline G07 proof index

All commands here read existing local files. The binder writes two new files
and the phase checker can explicitly seal four local anchors. They do not
launch an observer, fetch a remote file, open a FIFO, send a signal, execute
a guest command or change the source tree. The verifier reads the
G07 modules beside it and the
digest-checked G04 parser in the sibling evidence directory. Its eight
pinned module files match the control generator and capture checks.
The private observer, actual configurations and observation directories
are separate inputs. No physical owner is asserted here.

## Independent inputs

Use one interpreter and one path namespace for the binding and subsequent
checks. For Linux use canonical absolute Linux paths. Do not move or rename
the bound directories later.

* ABS_OBS is the canonical G07 observation-loop-01 directory. The stored
  observer.py must match the reviewed observe_g07.py, SHA-256
  `26f76d3e0745f7d3c15db9054996219615eafbc18f1859a008dafbeb7b98f9a7`.
  Only its bytes are hashed. The reader checks the launch contract and
  the identity object, never executes the observer and never starts a loop.
* ABS_CONTROLS is an existing private directory, disjoint from ABS_OBS.
  No proof index, reader pins or derived anchors may already exist there.
* BINDING_JSON is the completed G07 binding from the approved controls.
  BINDING_SHA is the SHA-256 of that exact file. Independent observations
  must supply runner and server PIDs, start ticks, start UTC, the actual
  Native15 runtime SHA-256 and actual launcher SHA-256. The supervisor PID
  is separate. The host boot ID, 773-byte argv SHA-256, HTTP port 26415,
  installed1280 read-only layout, G02 initramfs and G07 paths are fixed.
  Empty, stale and mixed G06/G07 values are rejected.
* IDENTITY_SHA covers the exact observer identity.json. FIRST_PROOF_NAME
  is a directory basename, FIRST_SNAPSHOT_SHA the independent SHA-256 of
  its snapshot.json and RUNNER_START_STAT_SHA the digest of the original
  runner start record. Its before and after copies must match. Select a
  nonterminal first snapshot that already contains the boot header, guest
  release and a complete runtime sample.
* The checks rely on independently retained seals. Recomputing a new seal
  over an untrusted replacement cannot establish provenance.

## Binding and replay

```sh
python3 -B bind_g07_reader.py --private "$ABS_CONTROLS" --observations "$ABS_OBS" \
  --binding "$BINDING_JSON" --binding-sha256 "$BINDING_SHA" --supervisor-pid "$SUPERVISOR" \
  --identity-sha256 "$IDENTITY_SHA" --initial "$FIRST_PROOF_NAME" \
  --initial-sha256 "$FIRST_SNAPSHOT_SHA" --stat-sha256 "$RUNNER_START_STAT_SHA"
```

Record the returned reader_pins_sha256 independently as READER_SHA.
The binder creates proof-00.json and reader.pins.json exclusively, with
no overwrite or automatic retry. On any failure evaluate the retained
files before proceeding.

```sh
PINS="$ABS_CONTROLS/reader.pins.json"
python3 -B verify_physical_g07.py --pins "$PINS" --pins-sha256 "$READER_SHA" \
  "$PHASE" "$PROOF_NAME" "$SNAPSHOT_SHA" "$MODE"
```

| Phase | Mode | Result |
|---|---|---|
| early | check | Initial-prefix continuity and installed layout |
| prompt | check or seal | Driver, connector, first prompt and proof-01-prompt.json |
| started | check or seal | Optional pre-help boundary and proof-02-started.json |
| readiness | check or seal | Both help streams and proof-03-readiness.json |
| setup | check | Approved command, RAM script seal and returned prompt |
| manifests | check or seal | Six manifest rows and proof-04-manifests.json |
| dispatch | check | Xorg supervisor dispatch |
| pending | check | One or more complete status polls without readiness |
| ready | check | Display number and explicit ready response |

Check mode never writes an anchor. Seal mode creates only the named anchor
or requires byte equality with the existing one. Each phase needs the
independently retained SHA-256 of its snapshot.json. The started and
manifests windows can be short. Later transcript checks permit their
absence, while the full timeline explicitly requires the manifests file.

```sh
python3 -B g07_timeline_02.py --pins "$PINS" --pins-sha256 "$READER_SHA" \
  --config-sha256 "$SHA04" "$PROOF_NAME" "$SNAPSHOT_SHA"
python3 -B verify_g07_client_interval.py \
  --config "$ABS_CONTROLS/proof-04-manifests.json" --config-sha256 "$SHA04" \
  "$READY" "$CLIENTS" "$BOUNDARY" "$RESOURCE" \
  --collected "$COLLECTED" --publication "$SIX_LINES" > "$VERIFIED_INTERVAL"
```

The timeline checks the saved append-only prefixes through the supplied
nonterminal observation, excluding later files. Select an LF-complete
runner prefix ending outside a statistics group and at least two memory
samples. A partial interval is refused. No GPU workload is inferred.

Retain only successful verifier output. Record the SHA-256 of the exact
JSON stdout for the [coordinate check](coordinates/README.md). If there
was no independent manifests snapshot, use the last valid readiness
configuration and its separate seal for the client checker. The full
timeline still requires the separate manifests snapshot.

The client checker accepts any initial segment from READY through RESOURCE.
Omit both collection arguments until an actual local collection is available.
Use a verified ready prompt and its last fully recorded producer as the
pre-client baseline. CLIENTS must extend the ready prefix with the exact
approved echo, both manifests and an authenticated dispatch for that display.
BOUNDARY must begin after CLIENTS finished. RESOURCE must show a new resource
swap beyond BOUNDARY. A cursor, clear or increase within a non-atomic client
observation is insufficient. Collection checks the local static files twice,
the extending prefixes and the recorded presenter state machine. The returned
binding_sha256, validation_sha256 and ppm_sha256 can be checked against the
separate collection receipt and image. The validation seal covers the JSON
encoding with sorted keys and Python's standard separators. None of these
checks prove client execution, window contents, panel output or guest 3D.

## Offline tests

See [local reproduction](README.md) for the package checks. The proof tests use
synthetic observations and command echoes. The optional G07_PAYLOAD_DIR
supplies only static text for comparison. Without that directory the
full client echo test skips and the others use short synthetic echoes.
