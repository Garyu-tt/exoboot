# G07 terminal observations on 20 December 2026 UTC

The Native15 diagnostic started at 11:02:01 and stopped at 13:51:36
with raw status 3. The runner reported an unsupported guest instruction
at RIP `0000741b801dfbb1`. Its complete 15-byte fingerprint has SHA-256
`038329503c06bea54cf64b27c10670dda390c3361e384beb666d5957c7ae5219`.
The [metadata report](g07-closure.json) keeps these three observations
separate.

| Observation start | Recorded exchanges | Findings |
|---|---:|---|
| 13:49:03.504411 | 25 | Third completed status response, still pending. No ready or client dispatch marker. |
| 13:51:49.822432 | 27 | Raw status 3 and end time present. HEAD for the completion receipt returned 404. The terminal checkpoint was incomplete. |
| 13:52:09.085667 | 34 | All three terminal records matched their second reads. All three logs matched the preceding observation byte for byte. |

The archive contains 64 ordered observations and 1,611 recorded exchanges.
Six ranges observed file growth after size discovery. Each saved prefix
must extend its predecessor and match the final bytes. The last serial
prefix remained at 80,409 bytes. All 340 memory samples have the same
owner and the expected cadence. The observations were non-atomic.

There were 728 periodic runtime and fixed-cache pairs plus one final pair,
5,831,241,971 retired instructions and 723,414 calls. The presenter logged
1,596 resource swaps, three clears and no cursor swaps or readbacks.
No capture request was recorded. The capture facility closed with code
125. The GPU closed with zero rejected commands and zero backend failures.
This build has no submission statistics. The observations establish no
application rendering, Xorg readiness, physical panel image, guest 3D,
Plasma session or current process state.

## Reproduce locally

Run from the G07 evidence directory using Python 3.10+ and the unchanged
G04 and guest 3D interval siblings. Keep the private archive and original
manifests configuration outside the publication tree. Set `G07_ARCHIVE`
to the directory containing the proof folders and `G07_CONFIG` to the
original configuration. Its exact SHA-256 must be
`725d8e0851ae754bd87016e40d46d42b165f905305845f23694a422a0a4b3064`.

```sh
export G07_ARCHIVE G07_CONFIG
python3 -B verify_g07_closed.py "$G07_ARCHIVE" --config "$G07_CONFIG" | cmp - g07-closure.json
python3 -B -m unittest -q test_g07_closed
```

Without `--config` the same sealed archive and guest boundaries are
checked. Supplying the configuration additionally verifies the four
anchors, owner and three independent pending observations. The tests
skip private inputs when the respective variables are absent. They
verify that dropping the intermediate observation, reporting completion
early, altering terminal rereads or changing counters causes refusal.
