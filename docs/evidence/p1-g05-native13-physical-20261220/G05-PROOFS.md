# Offline G05 boot and Xorg checks

These scripts inspect bounded local copies of G05 observer snapshots. They do
not send commands, fetch files, reserve a run, publish evidence or access a
graphics device. The template is intentionally incomplete. This directory
contains no assertion that a physical G05 milestone was reached.

Use Python 3.9 or newer with the same G05 `g05_binding.py`, `g05_templates.py`
and `collect_g05_capture.py` modules as the controls. Keep the sealed G04 helper
source in its original evidence directory. Put the G05 modules next to these
scripts or put their directory on `PYTHONPATH`.

## Bind a private configuration after observing the process

1. Make a private copy of `proof.template.json`. Set `binding` to the complete
   JSON object from the independently checked G05 `binding.json`. This binds
   runner and server PID and start ticks, start time, boot UUID, port 26413,
   Native13 and launcher SHA-256 values and the fixed argument digest.
2. Set `supervisor_pid` to the independently observed launch supervisor PID.
   The checker compares it to field 4 in both saved runner start records.
   Set `observer_identity_sha256` to the SHA-256 of the original bytes of the
   G05 observer's `identity.json`, including its final newline if present.
   Leave all four `anchors` null until the corresponding snapshots exist.
3. Keep the original sibling `proof-YYYYMMDDTHHMMSS.ffffffZ` directories and
   their exact contents private. Protect the configuration and the independently
   recorded snapshot digests. The CLI never updates a configuration.

The configured binary, argument and launcher hashes, server identity and
original G02 initramfs require separate launch evidence. The checker validates
the binding format and run consistency. The log text alone cannot attest those
files or establish that a process is still alive.

## Verify the milestones in order

In the examples, `$CFG` is the private configuration path. Each other variable
denotes a specific existing snapshot directory for the indicated milestone.
Run only checks for snapshots actually collected.

~~~sh
python3 -B verify_g05_prefix.py --config "$CFG" "$EARLY"
python3 -B verify_g05_prefix.py --config "$CFG" "$PROMPT" --first-prompt
python3 -B verify_g05_readiness.py --config "$CFG" "$STARTED" --started-only
python3 -B verify_g05_readiness.py --config "$CFG" "$READINESS"
python3 -B verify_g05_xorg.py --config "$CFG" "$MANIFESTS" manifests
python3 -B verify_g05_xorg.py --config "$CFG" "$DISPATCH" dispatch
python3 -B verify_g05_xorg.py --config "$CFG" "$PENDING" pending
python3 -B verify_g05_xorg.py --config "$CFG" "$READY" ready
~~~

After each successful check that emits an `anchor`, compare
`anchor.snapshot_sha256` to the observer's recorded snapshot digest. Copy the
whole anchor object to `anchors[anchor.stage]` in the private configuration
before checking the next stage. Each anchor records the stage, snapshot name,
manifest digest and a digest over the process binding and verification settings.
Later checks reopen earlier directories, validate their identity and file
digests and check that all three log prefixes match byte for byte in time order.

The first prompt is required for readiness. Both the first prompt and the
completed readiness prompt are required for Xorg. A short pre-help or exact
six-line manifest snapshot may be absent. Leave the corresponding `started`
or `manifests` anchor null in that case. The later transcript must still
contain the complete startup and manifest sequences. The output lists the
independently checked earlier snapshots in `earlier_checkpoints`.

The early check requires at least one complete native runtime sample and the
guest release line. The first prompt adds the ordered G02 driver probes and
the connector and render node checks. Readiness requires the exact G05 echo,
device rows, read-only ext4 mount, six ELF records and both original Xorg help
streams. Xorg requires the G05 setup and start echoes, `G05_XORG_SEALED`, both
sets of manifest results and, for subsequent phases, the exact dispatch
response. Status polls require the approved echo and a closed status block.
Only the separate matching ready marker and display number count as ready.
A pending response can include an exit code. It establishes no liveness.

The result describes a non-atomic, historical prefix. Exit code 2 rejects a
missing, stale, terminal, incomplete or inconsistent snapshot. An Xorg ready
marker does not prove client authentication, guest 3D acceleration, a rendered
frame, orientation on the physical panel or a desktop session.

## Local regression tests

~~~sh
python3 -B -m unittest -v test_g05_proofs
G05_PAYLOAD_DIR="$OFFLINE_PAYLOADS" python3 -B -m unittest -v test_g05_proofs
~~~

The default fixtures use a temporary directory, synthetic process data, dummy
echoes for three commands, and a synthetic stderr stream. The second invocation
also checks the byte lengths and SHA-256 values of `readiness.txt`, `xsetup.txt`
and `xorg-start.txt` from the sealed G05 offline payload generation. Both runs
use the exact status echo. No fixture executes a guest command.
