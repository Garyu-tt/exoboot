# Offline G06 client and presenter interval

This is an additional audit of local files. It does not send guest commands, observe
a running machine, reserve a phase, signal a process or replace any delivery,
capture, export or collection guard. It does not need Xauthority or guest secrets.

Use the same private configuration and earlier anchors as the G06 Xorg checker.
All snapshot directories must be distinct siblings in observation order. The
checker accepts any initial segment of the four arguments. The returned phase
identifies the exact extent checked.

```sh
python3 -B -m unittest -v test_g06_client_interval
python3 -B verify_g06_client_interval.py --config "$CFG" "$READY"
python3 -B verify_g06_client_interval.py --config "$CFG" "$READY" "$CLIENTS"
python3 -B verify_g06_client_interval.py --config "$CFG" "$READY" "$CLIENTS" "$BOUNDARY" "$RESOURCE"
python3 -B verify_g06_client_interval.py --config "$CFG" "$READY" "$CLIENTS" "$BOUNDARY" "$RESOURCE" \
    --collected "$PRIVATE_COLLECTION" --publication "$SIX_LINES"
```

* READY is the last independently recorded pre-client Xorg ready observation.
  Its last presenter producer is the baseline. The display number comes from
  the verified ready status block. The ready echo must be the approved one.
* CLIENTS must extend READY with the approved 576-byte client echo, both sets
  of three successful manifest rows and the exact authenticated dispatch row.
  Its display must match the one reported by Xorg. The next shell prompt may
  be absent, partial or complete. No extra command is accepted.
* BOUNDARY is a separate observation begun after CLIENTS finished. Reading
  runner and serial within one observation is non-atomic. A resource already
  visible in CLIENTS or BOUNDARY cannot qualify as a new presentation here.
* RESOURCE must add a complete resource scanout or flush with a producer
  above BOUNDARY. A cursor, clear or increase in runtime counters is insufficient.
  Use LF-complete runner prefixes at READY, BOUNDARY and RESOURCE. A truncated
  frame across the boundary cannot count as new.
* The optional local collection is the private directory of the existing
  collector. Its two log prefixes must extend RESOURCE. The publication digest
  list, five static files including their second reads, original baseline,
  intent, signal status and presenter state machine are checked again. The
  recorded request can first occur on a cursor or clear. The first subsequent
  resource must have exactly one readback. The presenter can remain waiting
  for a new presentation after a signal. Absence of an immediate log record
  does not justify a repeat.

The evidence is limited to order of observations of append-only records. It
cannot determine the time of a buffered draw or the instant of signal delivery.
A single recorded request does not prove the number of external signals.
No application identity can be inferred from a resource counter. The client
script checks authenticated xdpyinfo success, one screen and positive dimensions,
then dispatches a supervisor. It does not report a successful xmessage exec
or a particular screen resolution. The supervisor's own output is redirected.
Retain the separate nonce-specific original-font and coordinate checks for
window content. A photograph is required for a panel observation. No GPU
acceleration, panel output or performance is inferred by this checker.
