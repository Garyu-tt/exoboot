# Independent S36 sample-boundary review

Run `python -B -m unittest -v test_constraints` here. The test imports the
public checker and its synthetic fixture from the sibling working area
or from the same directory if integrated. Temporary bundles stay under
this directory. No run archives are required.

The fixture reports five elapsed times of 1 through 5 seconds. The
original GPU verifier permits clock origins from 97.1 to 99.2 seconds.
The receipt admits three guaranteed samples, while the serial reply
admits just groups 3 and 4. Each time mutation regenerates the interval
seal and both exact CLI reports after checking that each individual
validator succeeds. Only the combined history is impossible.

## What changed the result

| Synthetic observation | Necessary consequence in seconds |
|---|---|
| All five rows already visible at the early after-read at 100.2 | Origin at most 95.2 |
| Only the first group still visible at the late before-read at 104.1 | Even allowing the next callback in flight, origin at least 101.1 |
| First two clocks visible at 100.2 and fifth clock still pending at 104.1 | Origin at most 98.2 and at least 99.1 |
| Serial boot observed at 98.5 and fifth clock pending at 104.1 | Origin before 98.5 and at least 99.1 |
| Missing final LF of third GPU or backing line at 104.1 | Fourth clock still pending, origin at least 100.1 |
| Missing LF of fourth progress line at 104.1 | Same lower bound, even though the third group is complete |
| Second progress absent at 100.1 and first byte of third runtime row visible at 100.2 | Two clocks a second apart would have to fit in 0.1 seconds |

Use the ordering in Skrillex `tools/linux/replay_system.c` at
`skr_linux_replay_progress_due`, and `tools/linux/replay.c` at
`show_progress` and `show_statistics`. The current runner sends the
progress line including LF to stderr, obtains the elapsed clock reading,
then writes the runtime line. The pinned GPU parser requires these
lines to be adjacent. For a directly recorded append-only stderr file,
the byte position just before the first runtime character is the one
position that permits either side of the clock read. A shorter observed
length at a before-read places a lower bound on that clock. A longer
length at an after-read places an upper bound. Recheck this assumption
if a future recorder buffers or reorders output.

Intersect all constraints with the original origin bounds and the boot
observation. Use this intersection only to reject an impossible history.
Keep the original wider bounds for selecting samples. This preserves the
receipt analysis even when the join knows more about possible offsets.
No wall-clock alignment or attribution of device submissions to a
specific process follows from the test.

The suite also checks possible in-flight writes in all three log formats,
changes to serial, runner and argv bytes, and reserialized JSON with
unchanged values but different output bytes.

## Review results

| Checker SHA-256 prefix | False acceptances across 13 negative time cases |
|---|---:|
| `127471e707042dc3` | 13 |
| `e90a58c65825ce2d` | 5 |
| `a6bf4ae082393686` | 0 |

The final reviewed checker SHA-256 was
`a6bf4ae082393686208d1440428510657cd9e5d968ac5d67f13dc92a0f8071e5`.
All 11 independent test methods and all 12 original test methods passed.
The latter used `test_interval.py` with SHA-256
`113aaad9efaab505a9e04cae6481933bb530e030dceefef7916711a4b423da32`.
Historical drafts are identified for reference only. The local suite
exercises the supplied version of the checker.
