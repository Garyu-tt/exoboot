# One-shot read-only S34 HTTP observer

Prepared offline on 2026-12-18 for root. No HTTP request, socket, Switch, USB,
serial, input, signal or guest-control action was performed in this lane.

Source: `tools/p1/observe_s34_http.py`, 13,319 bytes, SHA256
`29a984aa6eb2d468c1f0662710ca9fe53e0eed07e6b8180e201288902ee88262`.
It uses only the Python standard library. Importing it performs no I/O.

## Fixed observation contract

The only remote methods are HEAD and GET, at `http://172.31.0.2:26380`.
Redirects and environment proxies are disabled. Socket/open timeouts are at
most five seconds. A 60-second observation deadline is checked before each
request and each bounded body read; one already blocked read can take up to
its five-second socket timeout. There is no retry loop or background process.

Static sample identity is checked before and after the log reads, including
byte equality of both copies:

| Record | Expected value |
|---|---|
| `runner-pid` | `31202` |
| `runner-start.stat` | PID31202, field22/starttime8978916 |
| `start.utc` | `2026-12-18T23:36:13Z` |
| `host-boot-id` | `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6` |

Each log is measured with HEAD and then fetched with an explicit positive
`Range: bytes=start-end`. GET must return206 with a single, exact Content-Range
and matching Content-Length. An ignored Range returning200 is rejected before
its body is read. Encodings, duplicate/missing headers, invalid ranges,
shrinkage and short bodies are refused. Append growth between HEAD and GET is
allowed because the captured byte interval remains tied to the HEAD length.
Zero-length logs are saved as empty files without an invalid range request.

| Source | Maximum captured bytes |
|---|---:|
| `runner.log` tail | 24,576 |
| `serial.log` tail | 32,768 |
| `memory-samples.tsv` tail | 4,096 |
| Optional first `runner.log` head | 16,384 |

`raw-status` and `end.utc` may return404. Partial completion publication is
represented explicitly. Existing values are bounded and validated, including
shell exit range and an end time at or after the pinned start. Missing terminal
records do not prove that the process is still running. Neither the static
identity nor HTTP alone is a live `/proc` observation.

## Invocation by root after staging the exact script

Use a fresh laptop output root. On the first call only, add `--initial-head`:

```sh
python3 -B observe_s34_http.py --output-root /path/to/s34-observations-01 --initial-head
```

Later one-shot calls use the same output root and omit that flag:

```sh
python3 -B observe_s34_http.py --output-root /path/to/s34-observations-01
```

The initial request creates an exclusive local `initial-head-request.json`
before any network call. A repeated explicit request refuses before network
access; this intent remains preserved even if the initial observation failed.
There is no automatic recapture. The first head retains the actual presenter
configuration/vendor/capture PID lines; it does not trigger capture or claim a
composed frame or physical panel observation.

Every call creates a new timestamp-plus-random observation directory. Full
received chunks and `observation.json` are written exclusively, flushed and
fsynced. Failures preserve received prefixes and response/request metadata;
success is reported only after the second identity check. Old observations
are never rewritten. File fsync does not promise directory power-loss
durability on every host filesystem.

Stdout is a compact JSON result: last complete progress and runtime-stat
lines, up to ten terminal fault lines, up to ten serial lines, two memory
lines and optional initial configuration. Long displayed lines are explicitly
marked as truncated; complete received bytes remain in their chunk files.
Possible leading/trailing fragments are excluded from the line summary.
The snapshot is explicitly non-atomic. Absence from a bounded window is not
evidence that an event never happened. Exit0 means validated observation;
exit2 means refusal or failure, with available evidence retained.

## Offline checks and review

`python3 tests/s34_http_observer.py` passed20 controls using only an in-memory
transport. It made no HTTP/socket call. Controls cover exact positive ranges,
bounded byte preservation, first-head intent, fresh later observations,
ignored200 responses, malformed/shifted ranges, growth/shrinkage,
missing/duplicate/encoded headers, short/timeout body preservation,
pre/post identity changes, zero logs, terminal404/publication/error cases,
redirect refusal, complete-line filtering and bounded displayed output.

The adjacent `offline-controls.json` binds the exact source/test/log hashes.
Full offline stdout/stderr are also retained here. The SSE lane independently
reviewed the exact production SHA above and found no concrete blocker in
range/size validation, bounded read1, failure preservation, before/after
identity, once-only head reservation, optional404 handling, clipped output or
the no-liveness/no-frame scope. The reviewer performed no HTTP/socket call,
test rerun or hardware action. Root remains the sole live observer operator.
