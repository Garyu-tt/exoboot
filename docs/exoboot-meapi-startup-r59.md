# R59 - opt-in Windows user startup

The per-user Windows Startup helper prepares a visible console shortcut
for the standalone gateway. No administrator rights, system service,
driver installation, hidden window or automatic registration. Preview is
the default action and does not write to Startup. Install and Remove are
explicit actions; existing shortcuts are not overwritten and removal
checks the shortcut description. The selected Python environment must
already contain the required dependencies. For real hardware an explicit
VID, PID and existing provisioned 32-byte key file are required; the key
contents are not included in the shortcut or printed.

Non-mutating synthetic preview:
    powershell -NoProfile -File tools/exoboot/meapi_startup.ps1 -Demo -Action Preview

The helper uses the existing Gateway reconnect loop to await the selected
USB device after Windows sign-in, rather than launching a new process on
every USB event. A normal shutdown returns zero; terminal worker failure
prints diagnostics and returns nonzero. There is intentionally no automatic
restart of a terminal protocol/authentication failure. The browser is not
opened automatically. The service remains local to 127.0.0.1 and uses the
existing USB protocol without changing device authentication. This is a
user logon launcher, not a boot-time system service. Installation and real
USB hotplug behavior remain unqualified.

Validation: 74 Python MEAPI tests (including two new exit/lifecycle tests),
Windows PowerShell preview and five invalid configuration cases, with
Startup state unchanged. Existing JS, route and visual tests. No startup
registration, physical Switch access or firmware deployment performed.
Native host R59, Safe R44. Existing R37 activation blocker persists.
