# Windows offline QA — shared interface build

Prepared 2026-12-17. **Execution plan only. No new binary has been launched.**
The root agent must first complete R20, build on the server, and provide the
application/test executable SHA256 manifest. This plan supersedes the old
build06 navigation plan for the new custom caption and canonical route tree.

## Admission and evidence

Use only a new task-owned directory beneath
`%TEMP%\ExobootCompanion-QA-20261217-3eb8805d\shared-ui` and the exact arguments:

```text
--offline --offline-profile shared-ui-20261217-3eb8805d
```

The corresponding settings directory must be the separate sibling
`%LOCALAPPDATA%\ExobootCompanion-QA-shared-ui-20261217-3eb8805d`.
If either new directory already contains another run, inspect it and select a
unique suffix consistently; never overwrite an unidentified run.

Transfer the final server bundle in hash-checked base64 chunks as used for the
urgent build. Check every chunk, reconstructed ZIP, extracted size and final
file SHA256 before execution. Use an explicit allowlist of the root-provided
application, test EXEs and synthetic ZIP fixtures. No installer, compiler, SDK,
driver, npm package or Python environment is installed on Windows. Text artifacts
that require byte identity must use base64 + `WriteAllBytes`: Desktop text writes
previously normalized LF to CRLF.

Before launch, record existing Companion processes without changing them,
ordinary settings SHA256, whether the normal HKCU Run value exists, OS/desktop
geometry and the final manifest. Existing owner processes are outside this QA.
Do not launch a normal-profile application or create shortcuts/autostart.

Write a launch receipt containing exact EXE path/hash, arguments, PID, UTC start
ticks, main HWND and `ExobootCompanion.NativeWindow` class. Before every action,
reacquire that PID and compare path, start ticks, command line and UIA ProcessId.
Use the standard .NET UIA client-side provider registration from the successful
urgent helper: load `UIAutomationClientsideProviders`, obtain
`ClientSideProviderDescriptionTable`, and call `RegisterClientSideProviders`.
The known first-call initialization failure permits one retry in that same
PowerShell process. Do not replace application accessibility or compile C#.

Raw receipts go under `review/windows/shared-*`; the final factual result goes
in `review/SHARED_UI_WINDOWS_QA.md`. Each assertion records the actual build hash.
No old screenshots, old check counts or old process observations count as a new
pass. Do not report unavailable physical gamepad/device checks as performed.

## 1. Native test EXEs

Run only the reviewed manifest entries that are present in the new bundle:
Protocol, Package (with bundled synthetic fixtures), SharedUi, Telemetry, Zephyr
and the forthcoming Gateway tests. Confirm actual filenames/arguments from their
current sources and CMake registration before execution. Do not infer that a
test exists merely because it is listed here.

The prior PowerShell runner waited before draining redirected pipes. The new
runner must start asynchronous stdout/stderr reads immediately after process
start, then perform the bounded wait, avoiding a verbose-test pipe deadlock.
Record the child PID/start time before waiting. On timeout, inspect that exact
child and retain its partial evidence; never rerun a potentially running copy.
Do not execute interactive `ZephyrHostPanel` as if it were a terminating test.

Gateway tests may bind their own ephemeral IPv4 loopback listener and synthetic
wire owner. They must never contact `127.0.0.1:8765`, use the provisioned key, open
USB, or delegate to an existing gateway. Preserve return code, elapsed time and
both streams for each EXE. Stop on a concrete failure and report it for a scoped
source fix before more builds.

## 2. Custom caption: actual pointer dispatch

UIA Invoke alone does not exercise `WM_NCHITTEST`. The following cases require
the Desktop mouse-click tool at a freshly observed point, followed by live UIA
state verification:

| Control | Current source ID | Required observation |
|---|---:|---|
| Main navigation buttons | 1050–1054 | A real pointer click changes the selected route/content. |
| Middle hierarchy row | 1000–1004 | A real pointer click opens its observed named route. |
| Caption Back | 9000 | Enabled after navigation; actual click restores prior route. |
| Minimize | 9001 | Actual click changes WindowPattern to Minimized; process remains owned/alive. |
| Maximize / restore | 9002 | Actual clicks alternate Maximized and Normal, with the accessible label and layout updated. |
| Close | 9003 | Final actual click closes only this process, with minimize-to-tray off. |

For each click, get the control's current UIA bounding rectangle and center.
Use `AutomationElement.FromPoint` to confirm the topmost element at that center
belongs to the same process and is the target or its descendant. Record the
coordinates and receipt time. If occluded or focus/ownership is uncertain,
activate the owned window through its supported pattern and recheck; never
click remembered coordinates or unrelated desktop pixels.

Restore a minimized test window through its owned WindowPattern, then resume
pointer checks. Caption click locations must land on the child controls, not
the drag strip. A short title-strip double-click may additionally verify
maximize/restore if its point is confirmed to be owned blank caption space.
No synthetic `WM_COMMAND` result substitutes for the pointer checks.

## 3. DPI, resize and three-column geometry

Read the current window/display DPI without changing Windows settings. Record
`System.Drawing.Graphics.FromHwnd(owned HWND)` DpiX/Y, monitor work area and UIA
pixel geometry. The previous host was 120 DPI; re-observe it. Cross-check the
caption controls against their source sizes (36 DIP controls should occupy
45 physical pixels at 120 DPI). Do not mark a 120-DPI pass based only on old
evidence or a registry preference. If the actual monitor is different, report
that limitation rather than forcing a global DPI change.

At the observed 120 DPI, use the owned WindowPattern/TransformPattern or normal
system resize interaction to test the default size, maximized size and a narrow
restored size near the 760 × 540 DIP minimum, bounded by the actual work area.
At each geometry, record the actual rectangle and verify:

- Exactly five large left navigation controls remain visible and distributed
  over the available height.
- The middle hierarchy and right context panel remain present; neither column
  overlaps the other or the caption.
- Middle route controls plus the contextual quick checkbox total at most five.
- The Guest and console-theme quick controls are reachable when present.
- Forms reflow/scroll and the bottommost actionable controls remain reachable
  with Tab, without activating them or overlapping the footer/status strip.

Capture the owned-window image only after checking the inset corners, edge
midpoints and center with UIA FromPoint. If another application covers it,
do not save unrelated pixels. Preserve dimensions, DPI evidence and image SHA.
Inspect the actual images for clipped labels, gaps, icon proportions and
light/dark contrast; geometry assertions alone do not establish visual quality.

## 4. Canonical routes and bounded hierarchy

Read the current labels from UIA and map to the source registry. Initial Exoboot
roots must be Home, Boot, Device, Connections, Settings (localized as selected).
The roots are IDs1050–1054; middle IDs1000–1004 are reused for current routes, so
their meaning must be observed afresh after every transition.

Follow Settings → System Setup → Zephyr. The same window changes to the five
canonical Zephyr roots: System, Modules, Connections, Exoboot, Settings. Activate
Exoboot and verify return to the existing Exoboot context. Repeat that cycle
twice and use caption Back to verify history without nested windows or an
ever-growing shell chain. Check prior selection and scroll when returning to
one visited route.

Visit System Setup → Preferences → Display / Input, which has five registered
children while the Settings quick checkbox consumes one visible position.
Verify paging/keyboard selection exposes the fifth feature without displaying
more than five middle controls at once or losing the quick control. Verify the
other Preferences groups remain reachable.

Use real keyboard input for Tab/Shift+Tab, F6/Shift+F6, arrows and Alt+Left after
confirming focus belongs to the owned process. Observe focus moving through the
left/middle/right columns and scrolling offscreen form controls into view.
Typing into an Edit or operating a Combo must retain native editing behavior.
XInput behavior is not physically accepted unless a real authorized controller
is available; the portable shared-intent tests cover only their stated model.

## 5. Unavailable owners and immutable offline mode

The launch must show Offline mode. All direct USB discovery/connect, Wi-Fi
connect, gateway connect, key import/remove, console file/boot/module mutations
and installation remain unavailable. Do not attempt an enabled-looking hardware
action to find out whether it writes; stop and report the guard defect first.
Never open the default live IPMI/gateway URL during this QA.

Theme Editor: the initial theme is unavailable/unsynchronized without a console
owner. Refresh and write controls3200/3202/3204/3207–3210 must be disabled. The
property selector3205 may remain usable to inspect declared field names; that
is not a value read or a permission grant. Toggling console-theme intent3105
must not label the local Obsidian fallback as synchronized.

Generic parameter routes: visit Backlight, a Boolean, a Choice and one LOCAL
action. Show the correct owner/unavailable reason. Editing/apply controls
3301–3305 remain disabled without an observed owner version. Read3300 may remain
enabled to produce an explicit unavailable result through the service guard;
it must not create a USB/gateway connection. Local-only native actions must not
be exposed as executable remote actions. Zephyr OS-dependent state remains
unavailable rather than displaying a fabricated running system.

## 6. RU/EN, appearance, Guest and update consent

Open System Setup → Companion settings. Select English/Russian3101 and
Light/Dark3100 through the actual native controls. Verify both global/middle
labels and representative Theme Editor/Generic/Update text change language.
Capture a readable light and dark view. Set a known final state for persistence
(Russian/Dark is the planned value). Autostart3102 remains disabled throughout
offline QA; no Run entry changes are authorized.

The quick Guest checkbox2106 is an intent setting and persists independently
of immutable `--offline`. Toggle it and confirm credential/IPMI/owner mutations
remain unavailable; changing Guest off must never lift the offline guard.

On Updates use only bundled synthetic `valid-native.zip`, `valid-deflate.zip`
and `reject-sha.zip` through the native file chooser:

1. No archive: risk checkbox2403 is unchecked/disabled and Install2402 disabled.
2. Validate the native fixture: checkbox becomes available while Install stays
   disabled offline. Verify exact complete RU text and native TogglePattern.
3. Toggle consent off/on; selecting a different archive resets it. Validate the
   replacement, check it, then revalidate to verify consent resets again.
4. Corrupt fixture: actionable rejection, consent off/disabled, Install disabled.
5. After valid consent, enable Guest: consent resets and becomes unavailable.
   Disable Guest: consent remains off until a fresh explicit check.
6. Verify the English risk label too. Do not click Install under any condition.

Finally validate a fixture and leave risk consent checked while Guest is off;
close by physical caption button9003, then relaunch the identical hash/arguments.
Language/theme intent persist, but the archive validation and one-shot update
consent do not. Separately persist Guest on, close/relaunch, observe it still on,
then restore the chosen final QA preference. Guest changes and consent are
observed live; do not infer a pass only from settings.ini bytes.

## 7. Close and report

Close only the last owned process normally, confirm its PID/start-time pair has
exited and no synthetic listener/test child remains. Recheck ordinary settings
SHA and normal autostart observation without restoring/overwriting either. If
another operator changed normal settings concurrently, report the observation
without attributing it to QA absent evidence.

The final report separates source review, actual native test execution, actual
pointer/keyboard checks, actual screenshots and unperformed physical-console /
gamepad tests. Existing unrelated design issues are recorded as such; broaden
testing only for a concrete new risk. Gateway/native tests do not prove firmware
installation, physical theme latency, A/B recovery or safe console flashing.
