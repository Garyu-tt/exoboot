# R55 - bounded WebSocket observer

Native host-only. Optional websockets 15.0.1 dependency (existing Sans-I/O
RFC6455 implementation, not a custom WebSocket parser). Enable with:

    python -m pip install -r tools/exoboot/requirements-web.txt
    python tools/exoboot/meapi_http.py --demo --port 8765

When installed, same-origin /api/v1/stream on the existing loopback port
advertises its capability. It sends one binary MEF1 record per next
credit: magic (4 bytes), big-endian JSON length (4 bytes), status JSON
(up to 4096 bytes), optional full PNG (up to 4 MiB). Status credit
omits the image. Browser sends the next credit after decoding.
Unchanged frame IDs send only metadata; intermediate frames coalesce
into a single latest-frame slot. A condition wakes on new frames or
after 500 ms for a heartbeat. No extra USB connection or capture.
Three concurrent streams, eight total HTTP handlers, three-second
socket inactivity timeout. Exact local Host and Origin required for
upgrade; cross-site requests rejected. No browser password, no LAN
listener, no mutating messages. Other credits are rejected; HTTP
status/snapshot endpoints remain. If the optional dependency is absent
or a stream fails, the browser falls back to HTTP polling. Pause stops
image delivery, resume requests a fresh stream. Epoch changes clear
the displayed image; a packet already sent cannot be revoked.

Validation: 60 Python tests with dependency, including four new real
WebSocket tests (coalescing, epoch reset, credit-only delivery,
origin/invalid message rejection, capacity and concurrent HTTP).
Without dependency: 56 passed, four optional tests skipped.
Three Node DOM-model tests; Microsoft Edge headless passed actual
WebSocket PNG decode, pause/resume, automatic password-free connection,
390px layout and disconnect; HTTP fallback also passed.
25 route tests and five boot-logo/geometry tests. New CI workflow
covers host tests both with and without dependency; remote CI not yet
verified. Dependency installed only in a temporary test directory on
the laptop, not globally. Browser input/power and standalone USB
gateway remain pending. No console access or firmware changes.
Native host R55, Safe R44. Existing R37 activation blocker remains.
