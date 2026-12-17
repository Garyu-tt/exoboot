# Exoboot Companion — user guide

This guide describes the current shared-interface integration branch.
[PROGRESS.md](../PROGRESS.md) records checks actually completed for a particular
EXE. Console features depend on real capability negotiation and replies;
installing newer firmware alone does not establish support for a feature.

## Starting the application

Run `ExobootCompanion.exe` on Windows 10/11 x64. No compiler, SDK, Python or
Node.js is required by the application. The embedded panel requires an installed
Microsoft WebView2 Runtime. Companion does not change device drivers automatically.

To explore the interface without Companion's console transport:

```powershell
.\ExobootCompanion.exe --offline --offline-profile ui-review
```

Offline mode disables USB discovery, connection and polling, automatic
reconnect, owner-key loading/import/removal, and changes to Windows autostart.
Navigation, local appearance, language, ZIP verification and logs remain
available. Firmware installation and console-setting changes are unavailable.

Use `--offline-profile` together with `--offline`. Names contain 1–64 ASCII
letters, digits or hyphens. The example stores settings and history in
`%LOCALAPPDATA%\ExobootCompanion-QA-ui-review`; other names use
`ExobootCompanion-QA-<name>`. Without a separate name the ordinary profile in
`%LOCALAPPDATA%\ExobootCompanion` is used. Normal startup retains its existing
behavior. An external IPMI gateway is a separate process: offline mode neither
stops it nor makes a loaded web page evidence of a console connection.

## Three permanent columns

The left column contains **exactly five Exoboot sections**, evenly distributed
through its height. The middle column contains folders, functions and a
contextual quick switch. The right column shows the selected row's detailed
inspector. Explicitly opening the function exposes its actual values and
actions. All three columns remain present in a small window;
detail forms reflow and scroll. Tooltips and Windows accessibility retain the
full names of compact navigation items.

When a detail form is taller than its viewport, a slim scrollbar in the current
theme appears along its right edge. Drag the thumb, click the track above or
below it, or use the mouse wheel. Only the form content moves; navigation, the
top strip and the footer remain in place. Embedded fields, lists and the web
panel retain their own scrolling.

The Exoboot roots come from its shared registry:

| Section | Main destinations |
| --- | --- |
| Home | Console status and A/B observations |
| Boot | Boot Manager and Virtual Platform |
| Device | Hardware, storage, diagnostics and power |
| Connections | USB/Wi-Fi connectivity, MEAPI and IPMI management |
| Settings | System Setup, Security, Maintenance and About |

At most five entries appear at a middle-column level. **Guest mode** occupies
one entry in Connections; **Sync console theme** occupies one in Settings.
If a folder has more children than fit beside its switch, Up/Down or the mouse
wheel over the middle column exposes the remaining portion. The visible range
is shown. The Back button lives in the top strip, outside the hierarchy list.

Root focus or hover selects that section immediately. Focusing or hovering a
middle row shows its short description and detailed read-only inspector.
Selection never connects or sends a write. Activate the row or **Open controls**
to enter its existing operational view.

The wind icon in the top strip and **Settings → System Setup → Zephyr** open a
shade over the current view. Its four sections are **System, Modules,
Connections and Settings**. Widgets use already received observations. There
is no Exoboot/Back/Exit menu entry or second shell instance. `Esc`, `B` or the
close icon dismiss it and restore focus. **Open controls** enters an existing
Companion view; selecting a widget performs no console operation. A shade does
not establish that an OS provider is running.

The top strip contains useful connection/interface state, received battery and
temperature, voltage and the PC clock. Missing readings remain unavailable.
Voltage is not available in this version of the top strip and explicitly shows
“— V”. Wi-Fi/Bluetooth state is not inferred from an icon. The original
chevrons, application title and actual resource version are on Home. Windows
and tray use the transparent cyan/mint Companion icon.

### Keyboard and gamepad

`A` or `Enter` on a selector/slider enters editing. Press again to confirm the
local selection; `B` or `Esc` cancels it. Console writes still require the
separate Apply action. Movement has an initial delay and accelerated repeat;
holding an action button never repeats a write.

| Input | Action |
| --- | --- |
| `Ctrl+1` … `Ctrl+5` | Open that global Exoboot section |
| `F6` / `Shift+F6` | Move to the next / previous column |
| Navigation arrows | Up/Down change the selected row and its preview; Left/Right change column |
| `Enter` / `Space` on a button | Activate the focused button |
| `Tab` / `Shift+Tab` | Visit available controls and the top strip, scrolling detail forms to the focused control |
| `Page Up` / `Page Down` | Scroll the detail form up / down |
| `Home` / `End` | Move to the beginning / end of the detail form |
| `Esc` while dragging the scrollbar thumb | End the drag |
| `Alt+Left` or the top Back button | Return through shared history |
| `Ctrl+,` | Open local Companion settings |
| `F5` | Read current data/theme/parameter again; in Updates, reverify the selected ZIP |
| `Alt+Space`, `Alt+F4` | Standard window system menu and close |
| XInput D-pad / left stick | Use the same navigation; change selection inside lists |
| `A` / `B` | Activate / go back; `B` first closes an open dropdown |
| `LB` / `RB` | Previous / next global section |

Gamepad input is accepted only while Companion's main window is foreground.
A button already held on activation or hotplug does not trigger an action.
Only movement repeats; holding `A` does not repeat installation or a write.
Native minimize, maximize and close buttons are in the top-right corner.
Drag the status strip to move the window; its borders remain resizable.
Inside WebView2, Tab belongs to the embedded page's own navigation.
`Page Up`, `Page Down`, `Home` and `End` scroll the detail form when the window
or a button has focus. Text fields, dropdowns, tables, sliders and WebView2
retain their own handling of these keys.

## Connection and owner key

Open **Connections → Connectivity → USB**, choose **Find devices**, select the
Exoboot interface and choose **Connect USB**. The console must be in its normal
MEAPI mode. RCM, mass-storage mode or a different USB device is not a MEAPI
connection. Selecting a row alone does not connect.

In owner mode, automatic reconnect uses a previously selected interface,
including a saved selection on a later normal launch. Explicit Disconnect
suspends it until a manual connection. Operations with an uncertain outcome
are never automatically replayed.

In **Settings → Security**, import an existing binary owner key of exactly
32 bytes. Windows DPAPI protects the local copy for the current Windows user.
Importing does not provision a key on the console. **Forget local key** removes
only the PC copy. Trusted-PC lists and one-time tokens require supported
firmware interfaces and are not simulated.

Enable **Guest mode** in the Connections middle column before a guest
connection. This preference persists. Changing modes retires the current
session and closes IPMI; then select and connect manually. Guest access uses
public PING/STATUS without loading an owner key. Key import/removal is disabled;
an existing saved key remains on the PC. A/B, setting writes, updates, IPMI,
autostart changes and automatic reconnect are unavailable. A guest-selected
device is not remembered for future connections. Guest mode can access real
USB hardware; use `--offline` to disable Companion's transport completely.

### IPMI and the shared gateway session

Open **Connections → Remote Management → IPMI / KVM**. Enter the URL of an
already-running official local gateway, normally `http://127.0.0.1:8765/`.
**Connect via IPMI** switches to that existing gateway; **Open panel** opens
WebView2 inside Companion. The Connectivity detail page has the same gateway
connection controls.

The direct WinUSB client and gateway must not independently occupy one USB
session. Switch through Connect via IPMI before opening the panel when direct
USB is connected. In gateway mode, parameter and theme operations share the
gateway's existing session instead of opening another native USB client.
Gateway operations are negotiated; an available page alone does not establish
that a management operation is supported.

Only HTTP(S) loopback on `127.0.0.1`, `[::1]` or `localhost` is accepted.
Navigation outside the selected origin and new windows are blocked. Companion
does not start a Python gateway or replace the panel with an external browser.
IPMI stays closed in Guest mode because the gateway has no supported read-only
guest contract.

## Shared theme and editor

A new profile defaults to **Exoboot Obsidian**. Its palette, original double
chevron mark and R01 vector icons come from Exoboot sources. Direct2D draws their geometry at destination size without enlarging small raster masks. Navigation
uses flat lists with unboxed icons. Resource provenance is recorded in the
[manifest](../third_party/exoboot_ui/SOURCE_MANIFEST.json).

**Settings → System Setup → Companion** offers local Exoboot Obsidian,
Light (Companion), and Follow Windows choices. The middle-column **Sync console
theme** switch records synchronization intent (`sync_console_theme`). Local
appearance remains active until the current session delivers an acknowledged
theme snapshot. It is not proof of connection: connection and synchronization
have separate status text. Windows high contrast takes precedence.

Older firmware without a theme interface reports unsupported status
(dependency F09). New firmware enables the editor only after capability probing
and an owner snapshot succeed. A disconnected, replaced or guest-transition
session cannot reuse an old palette as current synchronization evidence.

Open **Settings → System Setup → Theme Editor**:

1. Use **Read / reload theme** when no values have arrived or the displayed
   version is stale.
2. Choose Obsidian or one of the original Exoboot hues, then **Preview preset**.
   Accent and individual properties have their own Preview buttons. Enter
   colors as `#65CFFF` and numeric properties as integers within the shown range.
3. Wait for the console acknowledgement. Typing into a field does not change
   the application's palette optimistically.
4. **Save on console** persists the acknowledged preview. **Cancel preview**
   cancels that preview while preserving the saved theme. **Restore previous
   theme** asks the owner to restore its prior state; the owner reports when
   no such state exists.

If another editor changes the owner version, your typed draft remains visible,
but sending it is blocked until a reload. Companion does not silently substitute
a newer version or replay a conflicted write. Another editor's active preview
is shown explicitly. Fields unsupported by the owner are marked unavailable.

The current Windows renderer consumes 14 color roles, the dark/light flag,
graph colors, animation duration and reduced motion. Font resources, wallpaper,
opacity and layout metrics are not advertised as dynamically supported on the
PC; a supported owner may apply those fields on the console. Arbitrary resource
files are never loaded. A field being editable does not mean every renderer
implements the same presentation capability.

## Native setup parameters

**Settings → System Setup → Preferences** uses the shared catalog of existing
console settings:

| Folder | Parameters and native actions |
| --- | --- |
| Boot Configuration | Auto Boot, delay, Auto NoGC, Update Reboot 2 Payload |
| Power Configuration | Auto HOS Power Off |
| Display / Input | Backlight, shared theme, clock/DST, Joy-Con export, interface save |
| Startup / Data | Startup screen, boot-entry density, data verification, interface save |

Opening a parameter reads it from the owner. The detail area shows the received
value. For writable numbers, toggles and choices, edit the input and choose
**Apply to console**. Moving a slider or toggling a draft does not itself send
a write. Bounds come from the shared catalog. An old revision cannot overwrite
a newer one; read again and make a new decision after a conflict.

Actions requiring local confirmation, such as boot-entry selection, clock
editing and pairing export, are not started remotely. Their descriptions point
to the original console interface. A registry entry does not imply a remote
handler. Save boot options or `nyx.ini` through the console's native actions;
Apply does not promise additional SD persistence when the original handler
does not perform it.

## Status, files and diagnostics

Home and **Device → Hardware** show actual available observations. MEAPI
contains command responses; **Device → Diagnostics** contains graphs and log
export. PING + STATUS measures a real pair of requests. When supported
telemetry has not arrived, battery, temperature, capacity and firmware version
remain unknown. Graphs never use demonstration samples, and a MEAPI
implementation number is not substituted for a firmware version.

Boot Manager, SD files, Wi-Fi, modules and extra functions follow negotiated
firmware availability. Unsupported actions are disabled with an explanation.
Navigation does not automatically boot an OS, install a module or write a file.

## Updating with manual-restart risk acknowledgement

Open **Settings → Maintenance → Updates**. Select the official four-file ZIP:
`exoboot-payload.bin`, `bootloader/sys/exoboot-nyx.bin`, `README.txt`,
`SHA256SUMS.txt`. Exoboot's packager is `tools/package_exoboot_test.py`; the
original six-member CI artifact first requires official repackaging.
**Check package** validates structure, sizes, CRC, SHA-256, header and profile
in memory without installing anything.

For manual installation, check:

> I understand that after the update the console may fail to boot or may freeze, and I am prepared to restart it myself

Then separately choose **Install update**. There is no extra consent dialog.
The button requires a supported Native image, an authenticated owner session
and a suitable inactive A/B slot. Consent is bound to the verified archive and
session, and resets when either changes, on a guest transition, and before the
operation itself. It is not saved in Settings. Offline mode permits ZIP
verification and checkbox exercise, but cannot install an update.

The installer sends only the verified Nyx image to the native inactive-slot
mechanism, checks receipts and prepares the next trial boot. It does not flash
arbitrary ZIP members, replace the payload automatically, or reboot the
console. Restart the console manually after successful preparation.

**A qualified autonomous rollback after 60 seconds is not promised.** This mode
accepts that a manual restart may be necessary. Successful transfer does not
establish a successful boot. An indeterminate outcome is never automatically
retried: reconnect explicitly and inspect A/B first. SHA-256 integrity does not
authenticate the package publisher.

## Local settings, history and tray

**Settings → System Setup → Companion** contains RU/EN language, local
appearance, reconnect, autostart and close-to-tray. Autostart changes only after
an explicit toggle and is unavailable in guest/offline mode. With close-to-tray
enabled, Close hides the window; **Exit** in the tray menu ends the application.

**Settings → Maintenance → Operations** shows notification history. Diagnostics
exports sanitized logs and metadata to a chosen text file, excluding the key
store. [LIMITATIONS.md](LIMITATIONS.md) records detailed firmware and transport
boundaries.
