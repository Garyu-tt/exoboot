# R58 - local browser power panel

Adds Reload Exoboot, Restart console and Power off to the local Web Console.
Uses existing PowerPanel and single USB worker; no extra USB connection or
firmware change. Browser confirmation and current frame/epoch are required
by the UI. WebSocket requests are limited to the existing three actions,
and require a frame delivered in the current epoch. Other controller leases
block the request. The gateway atomically queues one action and clears
pointer and key input; desktop input is blocked while a power request is
pending. Existing worker preflight, expiry, ACK and reconnect handling
are reused. Gateway acceptance is not hardware completion. No automatic
command retry. A confirmed request already accepted by the worker cannot
be revoked by closing the tab. HTTP fallback remains read-only, as does
the standalone demo's power capability. Local browser needs no password;
no network listener or firmware-update interface is added.

Validation: 72 Python tests with optional WebSocket dependency, three
Node DOM-model tests, four new browser-power tests using simulated
receipts, and real Edge/Playwright confirmation/cancellation and
ACK display against a synthetic session. No physical operation or
deployment. Native host R58, Safe R44. R37 activation blocker remains.
