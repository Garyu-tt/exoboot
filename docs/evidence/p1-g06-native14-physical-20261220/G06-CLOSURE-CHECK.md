# Offline replay of the G06 terminal evidence

G06 began at 04:50:37 UTC on 20 December 2026 and ended at 07:22:25 UTC
with raw status 3. The final observation began at 07:22:48.581933 UTC and
finished at 07:22:49.246021 UTC. Its snapshot SHA-256 is
`7105253cde00488317078e77bf5ebcdb3c09abba5cfefa89fff2275ec9d810b0`.
These timestamps describe the stored run and the later observation separately.

The [metadata report](g06-closure.json) includes seven milestone hashes,
the three final log hashes, terminal receipts and final counters. No raw
serial output, Xorg output, request headers, paths from the guest or
authentication material are published.

## Reproduction

Run in this directory with Python 3.9 or later. Keep the existing G06
verification modules and the sibling G04 and guest 3D interval evidence
directories in place. Use local, immutable copies of the G06 observation
directory and the private manifests-stage configuration described in
[G06-PROOFS.md](G06-PROOFS.md). Keep both outside the publication tree.

```sh
export G06_ARCHIVE=/path/to/closed-observations
export G06_CONFIG=/path/to/proof-04-manifests.json
python3 -B verify_g06_closed.py "$G06_ARCHIVE" --config "$G06_CONFIG" | cmp - g06-closure.json
python3 -B -m unittest -v test_g06_closed
```

Without the private configuration the verifier still checks the entire
pinned archive and replays the guest transcript at the stored boundaries.
Supplying the configuration additionally checks its canonical digest,
the four earlier observation anchors and the independent pending-phase
verifier. The resulting aggregate is identical. Tests requiring private
inputs are skipped if their environment variables are absent.

## Checks and boundaries

* All 14 observations through the specified terminal directory are replayed
  in order. The metadata chain covers the directory names, snapshot digests
  and request-list digests. The 359 stored exchanges include two ranges
  whose source files grew between size discovery and the read. Every saved
  prefix must extend its predecessor and match the final bytes. All three
  terminal records must match their second reads.
* The original guest checks completed through dispatch of the X server
  supervisor. The last status response was pending. The 71,957-byte serial
  prefix stayed unchanged through the terminal observation. No ready marker
  or authenticated client dispatch was recorded.
* The runner stopped on an unsupported instruction at RIP
  `0000742c480f7024`. Its complete 15-byte fingerprint has SHA-256
  `6c50696b89535543dbb28b3f0551eefba2beb99f10d327b2d7572c8bf096aa28`.
  The verifier checks 660 progress intervals and the final adjacent runtime
  and fixed-cache records, including monotonic counters and cache partitions.
  The final totals were 5,286,739,919 retired instructions and 657,313 calls.
* The presenter reported 1,816 resource swaps, three clears and no cursor
  swaps. Its two scanouts and 1,814 flushes included no readback. The capture
  facility closed without a logged request. Its closure code of 125 does
  not negate the recorded resource swaps. No GPU submission statistics
  were emitted. The host GPU close counters record zero rejected commands
  and zero backend failures.
* All 304 memory samples have the same runner identity and the expected
  cadence. Their extrema apply only to those samples. Observation snapshots
  are non-atomic. This verifier cannot establish live process absence,
  instruction ownership, client rendering, physical panel contents, a KDE
  session or guest 3D acceleration.
