# R53 - MEAPI HTML observer

Superseded local login behavior: see exoboot-meapi-local-r54.md.

Native desktop gateway and standalone synthetic demo now serve an adaptive
HTML/CSS/JS observer from the exact local origin. Open the URL printed by:

    python tools/exoboot/meapi_http.py --demo --port 8765

Enter the ephemeral gateway Bearer token from the local terminal. It is kept
only in JavaScript memory; not in URL, cookies or web storage. Disconnect,
authorization denial and page exit clear it. Static assets are public on
loopback, but status and screenshots still require authentication. The API
remains read-only and loopback-only. No remote access or network deployment.

The console shows the 1280x720 display, session epoch, frame number, age,
capture time, payload size and available capabilities. Only one poll is in
flight, with 500 ms delay (1000 ms paused), a 5-second deadline, and no
duplicate snapshot fetch for an unchanged frame ID. Epoch mismatch, loss of
connection or API failure clears the image; pause continues checking status.
Previous Blob URLs are revoked. Already delivered images cannot be revoked
until the browser notices session loss. Polling is not a real-time stream.

Validation: 56 Python MEAPI tests, three Node DOM-model tests, 25 source
route tests, five visual/boot-logo tests, and real Microsoft Edge headless
test: authenticated demo login, decoded PNG 1280x720, responsive 390px
viewport without horizontal overflow and disconnect. Optional browser test:
    node tests/exoboot_web_browser.cjs
Use MEAPI_EDGE to override the installed Edge executable path. It launches
only a synthetic loopback demo and a temporary browser profile.

No physical Switch or production deployment. No firmware rebuild; Native
host code advances to R53, Safe remains R44. R37 activation blocker persists.
Next: browser streaming and controlled session architecture.
