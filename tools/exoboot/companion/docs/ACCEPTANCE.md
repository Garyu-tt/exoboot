# Acceptance procedure

This document separates implemented source, automated execution, and physical
qualification. Actual results belong in `PROGRESS.md` and `review/VALIDATION.md`.

## Offline regression

After the R20 digest passes, build the project with the pinned toolchain. Run
`ExobootProtocolTests.exe` and `ExobootPackageTests.exe tests/fixtures` on Windows.
They use synthetic bytes and never enumerate or open a USB device. Protocol tests
check upstream golden frames, CRC, identity/sequence boundaries and A/B schemas.
Package tests check the four-file overlay, malformed archives and SHA-256 vectors.
Fixtures are explicitly nonbootable test data.

## Windows application

Use a separate test directory. Check the EXE's hash before running it. Do not
install a compiler, SDK, Python or Node.js. Record Windows version, architecture,
WebView2 Runtime version and actual process/window observations.

1. Start without a console selected. Verify twelve navigation pages, unknown
   telemetry, responsive resize, visible focus and keyboard navigation.
2. Change language and theme, restart, and confirm persistence. Check 100%, 150%
   and 200% DPI where the host can provide those environments. Record untested
   scale factors instead of claiming them.
3. Inspect the notification history, export a report, and verify that credentials
   are absent. Exercise tray restore/exit. Autostart remains off unless explicitly
   testing that setting, and any test-created Run value must be restored.
4. Validate a synthetic known-good ZIP and a malformed ZIP. Integrity success must
   leave installation unavailable. No console writes are involved.
5. Open embedded IPMI against an existing authorized local gateway. A gateway page
   is not hardware evidence. If no gateway exists, record the unavailable state;
   do not fabricate a successful live-console check.

## Physical Switch: separate gate

No firmware flashing, staging, activation, reboot, key enrollment, or power
operation is performed automatically during development. With the owner's
explicitly selected physical device, the read-only acceptance scope is WinUSB
enumeration, EMH1 handshake, PING/STATUS, key-authenticated INFO/A-B, unplug/replug,
and shutdown during a pending read. Record device/firmware provenance and actual
observations. Do not import or expose a key without an owner-provided source.

## Autonomous A/B release qualification

Firmware must supply and prove console-owned 60-second trial recovery before
Companion can expose installation. Required evidence includes a versioned
contract, inactive-slot target selection, journal durability, image verification,
boot confirmation and power-loss cases. Test unconfirmed boot with the PC unplugged
and with the application closed. A host timer or a UI capability toggle cannot
satisfy this gate. The current source contains no install or activate API.
