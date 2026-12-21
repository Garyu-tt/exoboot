# S36 Plasma and device submit interval

This offline check joins the original S36 prefix and GPU interval checks.
It reads one closed local folder. The public Python sources are SHA-256
pinned. No guest program runs. No new guest markers or device actions
are needed for this comparison.

## Reproduce the synthetic tests

Use Python 3.9+ with the adjacent Exoboot evidence directories or the
workspace layout `../../exoboot/docs/evidence`. All synthetic files are
temporary and stay under this directory.

```sh
sha256sum -c SHA256SUMS
nice -n 19 taskset -c 0 python3 -B -m unittest -v test_interval
nice -n 19 taskset -c 0 python3 -OB -m unittest -q test_interval
```

## Required closed records

Combine the files specified by `p1-stock-plasma-prefix-20261220` and
`p1-guest-3d-interval-20261220`. Use the same exact `receipt.json` for both.
Preserve `serial.log`, `stock.json`, `session.json`, `link.json`, `argv.nul`,
`runner.log` and `interval.json`. Also retain the exact successful CLI stdout
from `check_prefix.py` as `prefix.json` and from `check_submits.py` with the
Plasma receipt option as `submits.json`. Both are recomputed byte for byte.
Obtain all four pins independently. Keep the records private.

```sh
python3 -IB check_interval.py "$FOLDER" --evidence "$EVIDENCE" \
  --link-sha256 "$LINK" --receipt-sha256 "$RECEIPT" \
  --interval-sha256 "$INTERVAL" --binary-sha256 "$BINARY"
```

The CLI and public `verify` entry point now require a pinned candidate
report for this runner and its compiled statistics format. Exit 2 means
the evidence did not pass. Exit 0 reports the matching candidate, report
digest and positive device delta under `s36-probe-interval-review-v2`.
All currently reviewed packages use the four-row format (backing 0).
The stream parser retains the test cases for versions 1 and 2. Those
formats require separately reviewed builds before admission.

The join checks host boot, PID, start ticks, guest boot, binary and argv
digests across the records, and distinct original serial and runner files.
The exact 1,040-byte S36 argv digest is fixed by the public candidate.
A changed plan needs a fresh review. The binary pin must come from a
separate build audit.

## Time and attribution

The original GPU verifier uses the whole receipt window. The serial END
observation precedes the independent status observation and the window end.
For every permitted runner clock origin O, two distinct sample times must
satisfy `receipt.start < O + elapsed < link.reply`. The checker recomputes
the origin bounds and selects the earliest and latest eligible groups.
Nonempty successful submissions and payload bytes must increase between
them without a reset. Equality at either boundary fails.
The origin must also be consistent with the boot prefix and all four
observed runner lengths. These constraints only reject impossible histories.
They never increase the eligible sample set.

### Clock boundary at a partial callback

Skrillex runs the progress callback before the statistics callback in
`tools/linux/replay_system.c` lines 200–208. In `tools/linux/replay.c`
lines 99–103 write the complete progress line including LF. Lines 120–137
read CLOCK_MONOTONIC before writing the first byte of `runtime-stats`. This
assumes the original append-only, synchronous, unbuffered stderr required
by the GPU verifier. Forwarded or delayed records are unsupported.

| Reviewed source | SHA-256 |
|---|---|
| `replay_system.c` | `65c6a2ba44281ef15f72bbaf1df067359c2f902d7511a8045c0c93940bf6edda` |
| `replay.c` | `583dd05edcc57d7d305783a909101acdc1c196ce76474ea54cc0db47a2bd940c` |

Let B be the byte offset of the first runtime byte. For a before-read
length below B, the progress LF is still missing, so the timestamp cannot
precede the before-read observation. For an after-read length above B, the
timestamp cannot follow the after-read observation. At exactly B the clock
may be on either side. Use the first pending timestamp and the last visible
one, intersecting all bounds together. A partial fixed-cache, GPU or
backing row still belongs to the preceding callback.

The regression tests cover an incomplete callback in all three backing
modes, a missing progress LF, and a visible runtime byte too early for the
previous progress observation. They also allow legal cuts exactly at B.

### Interpretation

In the synthetic test the full interval has four nonempty submissions,
the receipt pair has two and the stricter pair has one. A separate control
has growth only outside the guaranteed pre-reply pair. Both original
checks accept that control and this join rejects it.

The stock probe buffers BEGIN through END until after its final recheck.
The observed reply time can lag actual completion. To prove overlap with
the guest process itself, independently bound its lifetime with two
observations of the same running guest instance around the sample bounds.
Retain the guest boot ID, probe PID and start ticks, verified script identity
and host-clock brackets. The bundle alone lacks those observations.

The reported KWin renderer, host GL configuration and device-wide submits
are separate. Software KWin remains software even if submits increase.
There is no Wayland client renderer measurement, application or context
attribution, proof of a draw, panel visibility or hardware execution.

## Independent boundary checks

The [independent review](BOUNDARIES.md) exercises the limits on
when a progress line can finish, when the runtime clock can be sampled
and when the first byte of a statistics row can appear. The two suites
cover 23 tests in total. The 13 incompatible synthetic histories from
the review are all rejected. Run both suites with the command below.

```sh
python3 -B -m unittest -q test_interval test_constraints
python3 -OB -m unittest -q test_interval test_constraints
```


## Instrumented build and first observation

Use the independently audited `package.binary_sha256` for the instrumented
runner. The [first installed1280](../p1-stock-installed1280-candidate-20261220/report.json),
[Native15](../p1-stock-native15-candidate-20261220/report.json),
[Native16](../p1-stock-native16-candidate-20261220/report.json) and
[Native17](../p1-stock-native17-candidate-20261220/report.json) packages have
distinct reviewed binaries. Each index entry binds the binary to the raw
report SHA-256, argument profile, two local CPU controls and telemetry
format. The report identifies the build. Independent measurements must
still establish which binary ran on the Switch and when.

The previous two explicit exclusions allowed synthetic records bearing
the uninstrumented G09 hash `9ebe719a…` and an unpublished digest
`81c69bb8…`. The updated tests demonstrate that both timelines still
pass the stream checks and both fail package admission. A swapped report,
a changed report digest and instrumentation absent at build time also
fail. The internal `_interval` function exercises timing semantics
independently in synthetic tests. Use `verify` or the CLI for review.

The probe buffers BEGIN through END. Retain the initial LIVE observation
without waiting for BEGIN. A measured bracket soon after probe start can
bound two samples that a pre-start bracket would miss. In the 18-second
synthetic cadence in `test_review.py`, an observation 3.6 seconds before
start leaves only one guaranteed sample by the 64.8-second reply.
An observation 1.8 seconds after start admits two. Keep every original
timestamp. A quiet desktop may have no positive device delta even with a
valid session report. Run the combined checks with the following command.

```sh
python3 -B -m unittest -q test_interval test_constraints test_review
```
