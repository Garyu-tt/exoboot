# Host timing for successful VirGL presenter swaps

The [patch](presenter-timing.patch) targets Exoboot
tools/p1/native-virgl-presenter.c at SHA-256
97fc14cbf53c85d4408ff8f53bb396b62a2c1e7aa9422c1ef2083c6794a51bef.
For a separate build apply with patch -p1 from the copy's root and add
-DSKR_DIAGNOSTIC_PRESENTER_TIMING=1. Omit the definition for the baseline.
The change adds no rendering, queue, readback, fence or polling operations.

Each successful swap adds one present-timing version=1 line after the
existing frame and any capture publication result. Six CLOCK_MONOTONIC
timestamps in nanoseconds bracket present entry, the compose fence call,
eglSwapBuffers and successful observation of the consumer counter.
Kind IDs 1, 2 and 3 mean resource, cursor and clear. Cause IDs 0 through
4 mean scanout, flush, cursor, disable and reset. The readback bit includes
attempts, even when a GL error cleared the legacy capture bit. A failed
clock, invalid time or in-frame regression produces clock=0 and zero
timestamps. The helper restores errno.

## Offline checks

~~~sh
python3 -B test_timing.py
python3 -B check_patch.py "$EXOBOOT/tools/p1/native-virgl-presenter.c"
python3 -B summarize.py "$CLOSED_LOG" --sha256 "$EXPECTED_SHA256"
~~~

The first two commands use synthetic inputs. The second reconstructs
the diff in memory and compiles only the added timing helper against a
fake clock with the local C compiler. It never runs the presenter.
For the third command, supply one complete LF-terminated stream from
presenter open through successful close. Optional --first and --last
select inclusive frame IDs after checking the whole stream. The reader
accepts up to 128 MiB and 64 KiB per line.

The analyzer requires one timing row for every consecutive frame, matching
producer, consumer, cause, kind, cumulative counts and readback state.
EGL counters may skip values. It reports nearest-rank p50, p95 and p99
by kind, with sample counts. Resource rate divides the count of eligible
consumer-to-consumer gaps by their summed seconds. Cursor and clear events
do not increase this count. Their elapsed time remains in a valid gap.
Clock faults, readbacks and capture attempts are excluded. Gaps never
bridge them. Without a positive measured interval the rate is null.

**These are host-side observations.** Resource swaps may repeat content.
The interval omits earlier texture import and producer work, includes
consumer polling delays and does not include physical scanout or panel
response. It cannot establish application FPS or input-to-photon latency.
Clock reads and logging add overhead. Budget up to 357 extra bytes including
LF per swap and review evidence limits before use. Measure the effect
against a baseline. No physical timing claim follows from these tests.
