# Gateway epoch and delivery review — R20

Status: **source review passed in this scope after the browser capability correction**. This report records source inspection and proposed regression commands only. No compilation, Python/JavaScript test execution, Windows executable, USB operation or physical-console test was performed for this report.

## Scope and result

The Companion WinHTTP client and the isolated firmware checkout's existing authenticated KVM owner, interface broker, HTTP endpoint and browser replica were reviewed together. Firmware base is `575b521debadb94074cf71643db8207a4ccdf3e0`; the new shared-interface extension is an uncommitted integration delta over that base. These source fingerprints identify the reviewed content independently of a later commit or build.

- WinHTTP stores a gateway epoch only after a valid successful PROBE. Later requests send that exact epoch. Successful replies require canonical unsigned 64-bit decimal epoch text, exact binary content type and a bounded body. Missing/malformed reply epoch retires a read with a protocol error; a different valid epoch retires it as session loss. A submitted mutation without a verified outcome becomes indeterminate, with no replay. A verified owner conflict remains a conflict and allows a fresh observation.
- HTTP requires the expected epoch for commands 2–6; initial PROBE can omit it. The broker compares it under the same lock used for queue admission, before readiness/dispatch. Stale intent receives HTTP 409 with `X-Exoboot-Outcome: not-sent`; malformed/missing required epoch receives 400/not-sent. Successful replies identify the gateway epoch. This guards the handoff between an old UI observation and a newly connected USB owner.
- The broker bounds its FIFO and deadlines. Expired queued work is never sent; timed-out running mutations are unknown. Completion is single-use, including the race where the worker returns after the deadline but before the waiter reacquires the lock. Reset retires queued/active work and late receipts. HTTP threads never sign or own USB transfers.
- The existing authenticated `Client` signs on the existing KVM worker. The new interface transfer uses the existing endpoints, one write and one read with a total deadline, without retry; ordinary screenshot transfer timing is unchanged. Session reset invalidates the broker along with existing frames/input state.
- Browser requests pin the gateway epoch and discard retired asynchronous replies. Replica values/events remain bounded and follow the canonical owner version/transition checks. Rendering updates supported CSS properties without rebuilding the KVM document. Browser polling intervals are scheduling choices; this review does not establish physical synchronization latency.

No remaining source blocker was found in this reviewed boundary. Compiler/runtime and whole-product acceptance remain separate gates.

## Corrected blocker

**G1 — medium, capability negotiation.** Browser PROBE decoding originally checked schema/count/mask but omitted `EXUI_CAP_THEME` (bit value `2`) from the capabilities word at byte offset 28. It could therefore accept a reply whose theme capability was absent. `interface-wire.js` now requires that bit, consistent with the native client. Negative fixtures explicitly reject capability words `0` and `1`. The corrected code and fixtures were reread; the fixture has not been executed in this review.

## Exact reviewed fingerprints

Paths in the first table are relative to the Companion checkout.

| File | SHA-256 |
|---|---|
| `src/gateway.cpp` | `11cc29bcecb1b9818b376bd28520c3f6e963a59666c21687f56d12c0bc902717` |
| `include/companion/gateway.hpp` | `1a726392967c56a3a222e179e302bde77ecccb0d243e62795326ddd2a6e3a9a0` |
| `tests/gateway_tests.cpp` | `5591a122d3fa6d2e220bdd40023fb26e3c03ef0ef95f9d60481e63f6e39cd191` |

Paths below are relative to the isolated `exoboot-integration` checkout.

| File | SHA-256 |
|---|---|
| `tools/exoboot/meapi_interface.py` | `7c1d9439bac92fb21792cefce9c58557b22bdb8fff5e7c55506633aced8be117` |
| `tools/exoboot/meapi_http.py` | `f12d4d8312dbebe2b4a286b262d122712a07844543e049385f2fe20fb81ac8f2` |
| `tools/exoboot/meapi_kvm.py` | `2de1d3bc99d9e64a067ae28ff14308b12caaa7cf82ac896a92acb7ebc9aaec2f` |
| `tools/exoboot/meapi_admin.py` | `bdcd90590376e72c54728f463de4b6ac7aa0cb384e79a35e2afdff51ef5dbee2` |
| `tools/exoboot/meapi_reconnect.py` | `492fb2262e556df8576a6dffe15dd46315ac6ca2b4db02b2c8b2ef10ed314384` |
| `tools/exoboot/web/interface-wire.js` | `445675750876bdbdcbb12cfad792ace95959a23b98cb93e5f8cbb08ca68955d1` |
| `tools/exoboot/web/interface-theme.js` | `23e5714565e1962e734f2e192f8b5ab9f33bd4f3ec64e00cb5734dcda5c1ce90` |
| `tests/test_meapi_interface.py` | `b1be3c53a07c9d2873d7fe769ca9c26c90654f8a28401ef17bd1a6241e154c18` |
| `tests/test_meapi_interface_http.py` | `09b19955d08882e360d9ca60b80e211aa786d6841fef9bba357e6f5d399fbd56` |
| `tests/exoboot_interface_theme.test.cjs` | `06e22ca68d4feb766f0b11cf5fcf243709b42a92906a48c3d9a3e33802e20ede` |

`tests/gateway_tests.cpp` uses the production GatewayClient against its own bounded, ephemeral loopback Winsock fixture and synthetic shared owner. It covers successful reads/events, not-sent versus unknown delivery, dropped/malformed mutation receipts, response epoch loss/change, content type/body bounds, outgoing epoch and verified owner conflict. Its independent fixture source review is assigned to the desktop-services reviewer; it is not represented here as an executed test or physical owner.

## Relevant regression plan — execute only after R20 authorization

The following files exist and were inspected for relevance. Their fixtures use fake clients, synthetic owner data or temporary loopback listeners; the listed commands do not launch the production USB gateway. Run from the isolated firmware checkout. The `PYTHONPATH` setting exposes test helper imports without changing the system Python environment; `-B` suppresses bytecode artifacts.

```sh
cd /workspace/scratch/3eb8805dcb6e/exoboot-integration
PYTHONPATH=tests python3 -B -m unittest -v test_meapi_interface test_meapi_interface_http test_meapi_admin test_meapi_kvm test_meapi_http test_meapi_reconnect test_meapi_gateway
node --test tests/exoboot_interface_theme.test.cjs tests/exoboot_web_console.test.cjs
```

| Test module/file | Specific regression boundary |
|---|---|
| `test_meapi_interface` | Single-worker signing, defined commands, transfer deadlines, queue expiry, unknown/late receipts, reset and stale-epoch admission. |
| `test_meapi_interface_http` | Exact HTTP framing/origin/headers, no generic signing endpoint, expected-epoch rejection before dispatch, not-sent versus unknown. |
| `test_meapi_admin` | Existing authenticated client framing/signatures and non-replayed receipt handling while adding the interface helper. All supplied transports are synthetic. |
| `test_meapi_kvm` | Interleaving of capture/input, latest-frame queue and no replay after an ambiguous command failure. |
| `test_meapi_http` | Existing status/frame/telemetry routes, origin/Host guards, cache invalidation by epoch and static web asset serving. |
| `test_meapi_reconnect` | Session reset, stale input/frame rejection, reconnect backoff and no replay, nonretryable errors, expected-disconnect behavior. |
| `test_meapi_gateway` | Exactly one injected worker, start/close lifecycle, bind failure, demo isolation and terminal worker handling. |
| `exoboot_interface_theme.test.cjs` | Theme capability bit, strict replica semantics, outgoing epoch binding, gateway session changes, late callbacks and supported CSS updates. |
| `exoboot_web_console.test.cjs` | Existing KVM browser polling, pause/disconnect, revoked frames and cross-epoch response rejection. |

If the existing optional `websockets` dependency is already available in the selected server test environment, also retain the adjacent browser control/stream regressions:

```sh
PYTHONPATH=tests python3 -B -m unittest -v test_meapi_browser_control test_meapi_ws
```

Those tests explicitly skip WebSocket cases when the dependency is absent; a skip must be reported as a skip. The pure control lease/reset cases remain relevant to the changed SessionState. The existing `tests/exoboot_web_browser.cjs` starts a separate Windows Edge process and demo server, so it is excluded from this source-only/server regression plan and belongs to a separately scoped browser runtime check. No unrelated networking/model suite is required to establish this particular change's boundary.
