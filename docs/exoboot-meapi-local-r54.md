# R54 - password-free local observer

The local browser connects automatically, with no login, token or password.
The gateway exposes read-only status and snapshots only on 127.0.0.1.
Exact Host, optional same-origin Origin, Fetch-Site, body and route
validation remain; no CORS or network listener. A local process can read
the observer API by design. Do not expose or reverse-proxy this listener
onto a network. Future Wi-Fi/LAN/VPN access requires a separate policy
and authenticated network endpoint. No firmware-side USB authentication
changes: the existing authenticated device protocol stays intact and
no extra browser credential is required.

R54 inserts this requirement change before the previous streaming
milestone. The local gateway remains observation-only. Browser input,
power, WebSocket, headless USB gateway and remote access remain pending.

Validation: 56 Python MEAPI tests, three JS state tests and real Edge
headless automatic connection without password input, decoded 1280x720
PNG, mobile layout at 390px and disconnect. Synthetic session only.
No physical console access, flash or firmware rebuild. Native host R54,
Safe R44. R37 activation blocker remains unresolved.
