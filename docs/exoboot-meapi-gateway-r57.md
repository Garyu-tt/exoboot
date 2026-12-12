# R57 - standalone MEAPI gateway

The standalone meapi_gateway.py entry point runs the existing USB owner and
loopback HTTP/WebSocket gateway without Tk or a desktop window. The browser
retains pointer/Joy-Con lease control. Existing USB device selection, key
provisioning, reconnect policy, epoch isolation and power worker are reused.
No password is required by the local browser; Wi-Fi/LAN remains unsupported.
Only one USB worker per service instance; do not run alongside desktop KVM
against the same device. OS/USB claim remains the hardware exclusivity guard.

Synthetic demo (never opens USB):
    python tools/exoboot/meapi_gateway.py --demo --port 8765

The real-device mode requires the existing explicit VID, PID and provisioned
32-byte key file. The key remains on the host; not a browser credential.
Optional WebSocket dependency is in requirements-web.txt. Shutdown closes
the listener and joins the USB worker; in-flight USB timeouts can delay exit.
The service exits on terminal worker failure. No Windows service registration,
autostart, physical hardware operation or firmware changes in this revision.
Browser power buttons remain a separate pending milestone.

Validation: 68 Python MEAPI tests with optional WebSocket library, three Node
DOM tests, actual Edge headless standalone synthetic gateway test including
password-free access, PNG decode, pause/resume and narrow layout. Four new
gateway tests cover worker ownership, lifecycle, demo isolation, bind failure
and invalid CLI. Native host R57, Safe R44. R37 activation remains unresolved.
