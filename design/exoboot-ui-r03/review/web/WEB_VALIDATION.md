# R03 Web theme validation

The archived evidence contains **22 passing Node tests** and **32 passing checks
in real Chromium**, with zero recorded JavaScript runtime errors. All device,
theme-owner, telemetry, input, and power data in these runs were synthetic. No
physical console or production USB gateway was used.

## Reviewed source

The exact nine-file source freeze is
`1c64c68f99e58c6c3a5ef75978478fcb2b3e3cc2eb4e6b5e80a2fec2917fbf96`.
`WEB_PEER_REVIEW.md` records independent review of the production adapter, codec,
wiring, graph changes, and test harness. Two findings were closed before execution:
media changes cannot revive a stale palette while resynchronization is pending,
and a fixture cleanup error cannot skip the later browser/server cleanup.

## Node result

`node-regressions.json` and its complete log record **19 interface/theme tests
plus 3 existing console tests**, all passed; zero failures, cancellations, or
skips. The log reports 286.894675 ms for this synthetic test run. This figure is
test-run duration, not device latency.

Coverage includes read-only request construction, bounded/immutable snapshots,
BigInt owner versions, editor-event transitions, gaps and replay, stale gateway
responses, limited streamed bodies, request cancellation, local-only preference
persistence, system media precedence, and the closed stale-palette case.

From the repository root, using Node v24.24.0 to match this recorded local run:

```sh
node --test tests/exoboot_web_console.test.cjs tests/exoboot_interface_theme.test.cjs
```

The current receipt records actual Node v24.24.0. The repository CI separately
specifies Node 22; this local result is not presented as execution on that CI
runtime or as a completed GitHub Actions run.

## Chromium result

`browser/result.json` identifies **Chrome/156.0.8078.149**, DevTools protocol 1.3,
32 successful checks, and an empty runtime-error list. The harness opens its own
temporary Linux browser profile and exercises the real Web UI and actual
loopback broker against an explicitly synthetic owner. Focus and gamepad intents
are test-driven; this is not physical controller or Windows input acceptance.

The checks include existing five-root navigation, the four-section drawer,
Russian/narrow layout, confirmation boundaries, KVM frame progression and DOM/
focus/route continuity during a theme delta, graph tokens, local follow opt-out,
fresh observation on opt-in, reduced motion, and forced colors. The fixture also
asserts that browser theme requests contain only PROBE, SNAPSHOT, and EVENTS.

The receipt records **59.26 ms** for a synthetic theme delta combined with a new
synthetic frame. It explicitly sets `physical_latency_claim` to false. This is
not a USB/console/theme-owner performance measurement or a physical 100 ms gate.

The two screenshots below are byte-exact harness outputs, visually reviewed for
this evidence package. They contain no desktop chrome, user identity, or private
host path. Every sensor value shown in the graph screenshot is supplied by the
fixture, **not measured on a Switch**. The source splits both trace and fill at
missing samples; the second image visibly retains two separate finite segments.

### Synthetic owner follow state

The Russian status explicitly labels the owner as synthetic. The screenshot
shows the existing settings layout with follow enabled; it is not proof of an
installed firmware interface.

![Synthetic owner theme-follow state](browser/web-theme-follow-1280.png)

### Synthetic telemetry and shared colors

The lilac graph trace/fill and navigation accents follow the same observed test
delta. The empty span between finite segments represents a deliberately missing
test sample.

![Synthetic telemetry showing separate finite graph segments](browser/web-telemetry-shared-theme-1280.png)

## Reproduce the renderer check

Use an isolated Linux QA environment with an existing Chromium executable,
Python, the gateway's optional `websockets` package, and the QA-only
`websocket-client` package. The latter provides the DevTools WebSocket client;
it is separate from `websockets`. Do not install dependencies on the owner's
Windows laptop for this check. The saved result does not identify all server
package versions, so it must not be represented as a completely pinned browser
environment.

From the repository root, set `EXOBOOT_QA_CHROMIUM` to the QA browser executable
and choose an unused evidence directory:

```sh
PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=tests:tools/exoboot \
python3 tests/exoboot_visual_browser.py \
  --browser "$EXOBOOT_QA_CHROMIUM" \
  --evidence build/qa/r03-web-run
```

The harness creates its own temporary browser profile and ephemeral HTTP port.
It does not use an existing signed-in browser. Headless rendering and the
harness's software-rendering flags do not qualify native GPU acceleration.
Published receipts remain under this review directory; reproduction outputs
belong in the separate chosen directory.

## Evidence and limits

`EVIDENCE_PROVENANCE.json` records every selected original/public artifact hash.
The source freeze, peer review, Node result/log, Chromium result, and both PNGs
are byte-exact copies. Browser stderr, private transport archives, machine
inventory, user profiles, and unrelated receipts are intentionally excluded.

The public firmware base still lacks MA_INTERFACE dispatch. These host/browser
results do not establish installed firmware support, owner persistence,
physical theme propagation, live device control, A/B recovery, or OS overlay
binding. Those remain separate acceptance tasks.
