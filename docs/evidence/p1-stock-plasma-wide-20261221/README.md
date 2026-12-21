# Offline S36 review with a landscape virtual output

The [Native18 stock diagnostic](../p1-stock-native18-candidate-20261221/observed/README.md)
has the GPU submit counters needed for this review. The live G10 diagnostic
has no such counters. Neither the physical G10 prompt nor a CPU control is
accepted as S36 evidence. There is no physical S36 session in this directory.

## Narrow profile

Only argument 24 of the [stock vector](../p1-stock-installed1280-candidate-20261220/candidate.py)
changes, to `--gpu-output=720x1280:0:wide-y`. The 30 NUL-terminated
arguments occupy 1,046 bytes with SHA-256
`5693e18403d864f8a50b65c9b91aa8793bc124a651aac06b655dff6aa0eff76f`.
The parser requires the view record immediately before the matching open
record in the original log. Rotation 0 is paired with flip_y=1 and a
1280×720 virtual view. Legacy rotation, missing or reordered records,
per-argument substitutions and the alternate wide selector fail.
Only the four-row statistics format, backing version 0, is admitted.

The [prefix](check_wide_prefix.py) verifies the four recorded owners at
boot, prompt, ready and reply, and the original session checks. The
[device check](check_wide_submits.py) checks counters, the argument bytes
and the runner identity. The [join](check_wide_interval.py) repeats both
reviews, reproduces their exact JSON and compares the serial and device
owners. It requires the separately pinned report and instrumented runner.
It reuses the [time and sample rules](../p1-stock-plasma-interval-20261220/README.md)
for strictly interior observations and positive device deltas. Groups
outside the confirmed window and groups with uncertain boundary timing
cannot establish the required pair.

## Reproduce

Use the LF checkout and Python 3.10+ from this directory. The 31 tests
passed in both modes. Four use the published package record to exercise
admission and refusal. Session fixtures and GPU intervals are synthetic.

```sh
sha256sum -c SHA256SUMS
python3 -B -m unittest -q
python3 -OB -m unittest -q
```

For a future closed archive retain serial.log, stock.json, session.json,
link.json, receipt.json, argv.nul, runner.log and interval.json privately.
Use the same receipt for each stage. Supply four independently obtained
SHA-256 values. Write the two intermediate reports only into new paths
on a review copy. Run the final check only after both succeeded.

```sh
set -eC
python3 -IB check_wide_prefix.py "$FOLDER" --link-sha256 "$LINK" \
  --receipt-sha256 "$RECEIPT" --binary-sha256 "$BINARY" > "$FOLDER/prefix.json"
python3 -IB check_wide_submits.py "$FOLDER" --interval-sha256 "$INTERVAL" \
  --plasma-receipt-sha256 "$RECEIPT" --binary-sha256 "$BINARY" > "$FOLDER/submits.json"
python3 -IB check_wide_interval.py "$FOLDER" --link-sha256 "$LINK" \
  --receipt-sha256 "$RECEIPT" --interval-sha256 "$INTERVAL" --binary-sha256 "$BINARY"
```

A positive join identifies activity on the device during the bounded
interval. It cannot attribute a submission to a particular process.
A software KWin renderer stays classified as software. Confirmation of a
physical session, panel orientation and client acceleration requires
separate evidence, including actual client renderer measurements.
