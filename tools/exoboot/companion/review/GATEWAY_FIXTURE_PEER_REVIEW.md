# Independent Gateway fixture source review

Date: 2026-12-17. Reviewer: desktop-services agent, independently of the test
author and GatewayClient author. Scope: `tests/gateway_tests.cpp` and the
`ExobootGatewayTests` CMake target. `src/gateway.cpp`, its header, shared wire
handler and the called platform URL parser were read to assess expectations.

**Disposition: no source blocker found in the reviewed fixture/target.** This is
source review only. No compilation, test executable, listener, Desktop command,
USB operation or physical-console action was run by this review.

## Isolation and real execution path

The fixture uses Winsock 2.2, `SO_EXCLUSIVEADDRUSE`, IPv4 `INADDR_LOOPBACK` and
port zero. Its actual assigned port is read with `getsockname` and passed to the
real `GatewayClient`. It neither assumes a free fixed port nor contacts the
owner's configured gateway. Accepted peers must be loopback. Each fixture owns
its listener, accepted sockets and worker thread; Winsock outlives them.

The Windows test executes the production WinHTTP code and the canonical shared
wire decoder/owner. It does not reimplement client error classification. The
synthetic owner is in-memory, has a fixed test epoch, and has no persistence
callback. Its authentication flag is explicitly synthetic. No key is loaded or
represented as a verified physical authentication.

Although the target links `device.cpp` to obtain the production error/protocol
implementation, no `DeviceClient` is instantiated or enumerated. The only
platform function reached through GatewayClient is the pure loopback URL
parser. There are no calls to data-directory creation, settings, key storage,
autostart or the physical USB API on the tested path. Linked import libraries
alone do not establish device activity.

## Windows sockets, bounds and cleanup

Listening and accepted sockets are nonblocking. `select` waits in at most
50 ms slices and observes the fixture stop flag. `recv`/`send` handle
`WSAEWOULDBLOCK` without unbounded blocking. Each request and response has a
three-second deadline, the header buffer is bounded to 8192 bytes, and request
bodies are constrained to the shared 12..480-byte range before word access.
The receive buffer is larger than every remaining accepted body read.

The request parser checks the exact method/path/HTTP version, duplicate headers,
Host, Origin, content type, custom interface marker, absence of transfer coding
and expected gateway epoch. An initial PROBE may omit its epoch; subsequent
requests must contain the pinned value `7`. This checks the actual outgoing
WinHTTP header rather than an internal client member.

The worker owns the mutable synthetic theme and injected-fault state. Only
atomic counters/revision observations cross to the assertion thread. Error text
is protected by its mutex. `finish()` signals stop and joins before reading the
error/counters; destructors preserve socket and Winsock lifetime. No external
process is terminated. The 30-second worker lifetime is a final bounded guard,
not a test runtime or a measured transport latency claim.

## Meaningful assertions

- Valid negotiation, snapshot, empty current delta, one preview and subsequent
  delta execute the actual shared protocol and verify owner values/revisions.
- `503/not-sent` and `409/not-sent` return before the synthetic owner is called;
  assertions require its revision to remain one.
- Unknown, dropped, malformed or epoch-invalid mutation receipts are injected
  after a real in-memory preview. Assertions require revision two, an
  `indeterminate` client error, retirement and exactly one mutation request.
- Incorrect content type, oversized reply and missing/changed epoch are tested
  on observation paths; no mutation or retry is permitted.
- The conflict case first applies a different editor's preview, then sends the
  original stale request through the real handler. A verified owner conflict
  preserves the client session and the other editor's state; there is no write
  retry.
- Request counts supplement exception assertions, preventing a test from
  passing merely because an expected error was raised after extra sends.

The fixture's `mutations` counter counts received mutation requests, not committed
owner writes. The separate owner revision assertion establishes whether the
fault occurred before or after execution. The stale-session fault verifies the
client's response to a broker refusal; the separate Python broker tests establish
actual compare-under-lock admission on reconnect.

## CMake target

The target is console-mode, uses the existing C++20 project policy and Windows
x64 gate, and explicitly defines Unicode, lean Windows headers and Windows 10
API availability. Winsock headers precede the Windows headers in the fixture.
`ws2_32` and `winhttp` are linked along with the dependencies of the reused
production objects; `exo_protocol` and `exo_interface` supply their public include
paths and common implementation. MinGW static linkage and reproducible timestamp
options are included in the existing test-target loop. WebView2 is not a runtime
requirement of this test. Successful symbol resolution still requires the actual
post-R20 build; this review does not claim a linker result.

## Coverage limits

No artificial stall currently exercises the client's wall-clock timeout branch;
the source has bounded fixture waits, but the test does not certify a five-second
end-to-end maximum. Typed FEATURE_READ/FEATURE_CHANGE, persistent SAVE/RESTORE,
cookie/redirect behavior and a real HMAC/USB gateway are outside this fixture's
assertions. Their absence is not reported as a pass. Current coverage is targeted
to the changed WinHTTP theme transport, epoch binding and delivery-outcome logic.

## Reviewed fingerprints

```text
5591a122d3fa6d2e220bdd40023fb26e3c03ef0ef95f9d60481e63f6e39cd191  tests/gateway_tests.cpp
e2b3e74aaa945051fdefbb9df6014ce78ccd98df02e391dbc0f52485b678a0c4  CMakeLists.txt
11cc29bcecb1b9818b376bd28520c3f6e963a59666c21687f56d12c0bc902717  src/gateway.cpp (read as compatibility context)
```
