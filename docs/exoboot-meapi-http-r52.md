# R52 - local read-only HTTP gateway

Superseded local token behavior: see exoboot-meapi-local-r54.md.

The optional --http-port flag of the existing desktop KVM attaches a read-only
view to its SessionState. No second USB connection, no extra device requests,
no credentials exposed by API. It mirrors only the latest complete frame,
invalidates it on epoch change/disconnect, and encodes/caches PNG on demand.

Standalone synthetic demo (no USB hardware):
  python tools/exoboot/meapi_http.py --demo --port 8765

Use the locally printed per-process Bearer token in the Authorization header.
The service binds exclusively to IPv4 loopback (127.0.0.1). Host and optional
Origin must match the actual local authority. No CORS, cookie, URL-token,
request-body or mutation support; responses are no-store. Token is displayed
in the local terminal, not an API response. Do not publish or reverse-proxy
this server: remote TLS, identity/roles and LAN/VPN access are future work.

GET /api/v1/status returns API version, source, connectivity, epoch, frame ID,
frame age, dimensions, capture metrics and supported capabilities.
GET /api/v1/frame.png returns a complete 1280x720 PNG with X-MEAPI-Epoch and
X-MEAPI-Frame headers; 503 if no frame exists. A client must discard old
epochs; an already transmitted response cannot be revoked. Snapshot is
read-only; no HTTP input, power, firmware update, or WebSocket endpoints.
HTTP server is serial with socket inactivity timeout, suitable for local
development, not a hardened multi-user network deployment.

R52 tests: five HTTP tests using real loopback requests (auth, host/origin,
read-only routes, PNG byte/CRC verification, epoch isolation and invalid
frames); 55 Python MEAPI tests overall, 25 route tests, five visual/boot
renderer tests. Desktop integration tested via synthetic SessionState.
No actual console interaction or GUI hardware acceptance. Firmware remains
the combined UI R2 / R48 device image; native host tooling R52. Safe and main
unchanged. R37 activation issue remains. R53: responsive HTML read-only view.
