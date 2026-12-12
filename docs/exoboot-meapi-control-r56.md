# R56 - local browser pointer and virtual Joy-Con

The existing local WebSocket stream offers an optional single-controller
lease in the desktop-owned USB session (firmware R45+). No user password
or additional USB device claim. The browser explicitly takes control
after receiving a complete screen image. Pointer clicks use 1280x720
coordinates; the keyboard uses the existing desktop Joy-Con mapping.
One tab owns the input lease at a time, other viewers observe. Desktop
pointer/keyboard/power submission is blocked while a browser owns input;
the original physical input arbitration remains in the firmware.

Full held-key snapshots, one coalesced click per credit, bounded eight-click
queue, epoch checks, explicit neutral claim and 1.5-second lease expiry.
The existing USB worker services input; WebSocket threads never invoke
USB commands. Release, disconnect, focus loss, pause and epoch reset clear
the lease or stop refreshing it. The worker checks expiration at service
points, not during blocking USB calls. A command already submitted cannot
be cancelled. Existing firmware-side input expiry remains unchanged.
Active control requests use a 75 ms metadata wait on an unchanged screen.
Very short taps may be coalesced; latency is not a measured guarantee.
HTTP fallback and plain snapshot clients remain read-only. Browser power,
firmware updates, LAN access, physical controller passthrough and standalone
USB gateway remain pending.

Validation: 64 Python tests with the optional WebSocket library, including
four new control tests; three Node tests, 25 route tests, five visual tests.
Real Edge/Playwright with a synthetic SessionState verifies browser click,
held key and release, explicit release and tab-close cleanup. Test:
    python -B tests/exoboot_web_control_browser.py
Requires Playwright and Edge (MEAPI_EDGE can override the executable).
No physical console operation, firmware change or deployment. Native host
R56, Safe R44; firmware activation R37 remains unresolved.
