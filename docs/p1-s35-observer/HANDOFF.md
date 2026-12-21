# Bounded S35 observations

`tools/p1/observe_s35_http.py` reuses the existing SHA256-pinned S34 HTTP reader
and observation loop without modifying either. It fixes the endpoint to
`http://172.31.0.2:26388` and requires a JSON identity record for the actual S35
runner. Fill the supplied template from freshly observed PID, process start
ticks and start UTC; the two numeric values must be JSON integers. Unresolved,
duplicate, malformed, predecessor-era or wrong-boot fields refuse before an
output directory or HTTP request is created. The config cannot select a URL.

## Invocation

Stage these three files together: `observe_s35_http.py`, `observe_s34_http.py`,
and `s34_observation_loop.py`. Keep the observed identity in a separate JSON
file. An explicit single read can request the initial head once:

```sh
python3 -I -B observe_s35_http.py once --identity-config /absolute/s35-identity.json \
  --output-root /absolute/s35-initial-observation --initial-head
```

Start the bounded loop inside WSL using a new, absent output directory with an
existing parent:

```sh
python3 -I -B observe_s35_http.py start --identity-config /absolute/s35-identity.json \
  --output-root /absolute/s35-observation-loop-01
```

Start copies and seals the wrapper, configuration and both inherited modules
into the exclusive output directory, then starts one detached observer owner.
`spawn.json` supplies its PID and command. Root must verify the actual process
starttime/boot and read `owner.json` and `latest.json`; do not repeat an uncertain
start. The `_run` mode is internal to that owned directory.

## Reused behavior and limits

The existing loop starts immediately and waits at least 60 seconds between
starts, without catch-up requests or automatic retry. Only its constants are
set to **240 observations / 14,400 seconds** in the imported instance. Each
observer remains bounded by the existing 60-second read deadline, five-second
request timeout and 65-second owned-child timeout capped by the loop budget.
Any observation error or raw-status stops the loop. Timeouts may end only that
owned local observer subprocess; no guest process is signalled or controlled.

The reader still uses exact positive byte ranges, rejects redirects and proxy
inheritance, retains bounded raw chunks, and checks all four identity records
before and after each observation. Its existing `observation.json` protocol
schema is retained. Each snapshot additionally gets `s35-contract.json` with
the fixed endpoint, exact identity and config/reader hashes. Every detached
call revalidates its copied configuration against `launch.json` before HTTP.

The helper never changes the guest, input, USB, network configuration or any
runtime file; it cannot trigger capture or claim KDE/liveness from HTTP alone.
The endpoint must already be served by root and outlive the observation period.
Scheduling bounds do not promise completion through host filesystem stalls.

## Offline validation

`python3 -B tests/s35_http_observer.py` checks unresolved configuration before
any output/transport, the S35 endpoint and identity through the inherited
in-memory HTTP fixture, rejection of S34 identity, changed-module refusal,
configuration binding and the 240/14,400 limits. It uses no sockets, remote
calls or detached processes. Physical S35 identity remains to be supplied by
root after launch.
