# Bounded detached S34 observation loop

Prepared offline for root from Exoboot `e562db6`. No helper mode, observer,
HTTP request, guest command or equipment operation was executed in this lane.
The launcher is `tools/p1/s34_observation_loop.py`, 120 lines. Syntax was checked
with Python AST parsing and compilation of the source string, without executing
it. `syntax.json` records the exact source hash.

## Invocation owned by root

Run inside WSL, passing the existing pinned observer and an entirely new output
directory whose parent already exists:

```sh
python3 -I -B s34_observation_loop.py start \
  --observer /absolute/path/observe_s34_http.py \
  --output-root /absolute/path/new-s34-observation-loop-01
```

An existing output directory refuses. Start validates observer SHA256
`29a984aa6eb2d468c1f0662710ca9fe53e0eed07e6b8180e201288902ee88262`,
copies those exact bytes and this launcher into the new directory, writes a
launch contract, and starts one detached child with redirected standard streams.
`spawn.json` records its PID and exact command. The child creates an exclusive
`run-once` guard; `owner.json` records its local WSL PID, process group,
`/proc` starttime and boot ID. `_run` is an internal mode, not a second start API.

## Bounds and retained evidence

The first observation starts immediately. Later starts are at least 60 seconds
apart, with no catch-up burst, retry or automatic restart. At most 120 attempts
are made within a 7200-second monotonic scheduling budget. An observer timeout
is the smaller of 65 seconds and the remaining budget. Only that owned observer
subprocess may be ended by Python's timeout handling; the helper never names a
guest PID, sends a process-group signal, accesses USB, selects a guest clock,
sends input or triggers capture.

Each attempt rechecks the copied observer's hash and invokes it with only
`--output-root`. It never passes `--initial-head`; root's earlier head remains
the authoritative initial observation. The observer stores its original bounded
chunks beneath `observations/`. The loop preserves complete per-attempt stdout
and stderr in numbered files, flushes/fsyncs them, and atomically replaces
`latest.json` with the parsed result or failure. Separate `loop.stdout` and
`loop.stderr` retain launcher-level output.

The first nonzero observer exit, timeout, pin mismatch, parse/contract error or
other attempt exception stops the loop. Any valid `raw_status`, including zero,
stops it immediately even if `end.utc` has not appeared. Neither absent terminal
records nor a successful HTTP observation proves live process state or KDE.
Cap completion is recorded as `wall-limit` or `observation-limit` with a stop
timestamp. Files are fsynced; directory durability across host power loss is not
claimed. The deadline bounds scheduled waits/child timeout, not host scheduler
or filesystem stalls. Root remains the sole operator of the physical run.

## Independent source review

The repo-state lane reviewed final SHA256
`32c384c56b839afb5009507734edf2906db58bf827b5e24d3b28cd0a25d2e61f`
without execution and found no code-level blocker in ownership, interface,
cadence, limits or stop behavior. Root must still verify the recorded owner PID
and starttime after the launching tool call returns: a new POSIX session alone
does not establish survival of every Windows/WSL/MCP caller-termination policy.
Likewise, a `raw-status` terminal observation may precede `end.utc`; it is not
a complete final archive seal. No extra test suite or equipment experiment was
introduced for this helper.
