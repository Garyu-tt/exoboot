# R22: UI Automation client-provider registration failure

Date: 2026-12-17. Investigation: native-UI agent; Windows observations and
read-only control probes: firmware-contracts agent. Application sources were
not changed and no compilation was run for this finding.

## Finding

The initial build06 PowerShell UI Automation tree reported native buttons as
`ControlType.Pane`, without supported patterns or keyboard focusability. This
observation was caused by the test client's failed standard-provider
registration; it did not establish an application accessibility defect.

The first explicit registration in Windows PowerShell
`5.1.26100.10248` failed with `System.NullReferenceException` in:

```text
MS.Internal.Automation.ProxyManager.LoadDefaultProxies()
MS.Internal.Automation.ProxyManager.RegisterWindowHandlers(...)
```

Repeating `ClientSettings.RegisterClientSideProviders` **in the same
PowerShell process** succeeded. The loaded standard-provider table contained
40 entries, from `UIAutomationClientsideProviders, Version=4.0.0.0,
Culture=neutral, PublicKeyToken=31bf3856ad364e35`. After registration, the same
unchanged build06 controls exposed their expected native-button semantics:

| Control | HWND | Native style | Extended style | UIA type | Keyboard focusable | Pattern |
| --- | ---: | --- | --- | --- | --- | --- |
| ID1050, `Система` | 2033690 | `0x50010000` | `0x00000000` | `ControlType.Button` | `true` | `InvokePatternIdentifiers.Pattern` |
| ID2000, `Подключить` | 5768362 | `0x50010000` | `0x00000000` | `ControlType.Button` | `true` | `InvokePatternIdentifiers.Pattern` |

Both native classes were `Button`. The style is
`WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON`; `BS_PUSHBUTTON` is zero.
The owning test process was PID6424, main HWND3999430. The first failing
registration stack and successful same-process retry are preserved together
in [visual06-proxy-confirmed.json](windows/visual06-proxy-confirmed.json).
Earlier client failures are in
[visual06-proxy-registration.json](windows/visual06-proxy-registration.json)
and [visual06-registered-tree.json](windows/visual06-registered-tree.json).

## Source checks and explanation

The reviewed application creates standard `BUTTON` controls with
`BS_PUSHBUTTON`, has no later `GWL_STYLE` mutation, and does not intercept
`WM_GETOBJECT`. Its button subclass forwards unhandled messages through
`DefSubclassProc`. The manifest requests Common Controls v6. These checks
did not identify a source change needed for this observation.

Microsoft documents that standard Win32 control support is supplied by
client-side providers, normally registered automatically:

- [UI Automation support for standard controls](https://learn.microsoft.com/en-us/dotnet/framework/ui-automation/ui-automation-support-for-standard-controls)
- [Client-side provider registration](https://learn.microsoft.com/en-us/dotnet/api/system.windows.automation.clientsettings.registerclientsideproviderassembly)
- [Microsoft ProxyManager source](https://source.dot.net/UIAutomationClient/MS/Internal/Automation/ProxyManager.cs.html)

`ProxyManager.LoadDefaultProxies` clears its one-shot loading flag before
inspecting the calling stack and loading the provider assembly. A failure in
that first attempt therefore explains why a second explicit registration in
the same host process can succeed. The observed stack confirms failure in
that method. The precise internal null dereference was not independently
instrumented; attributing it specifically to a PowerShell dynamic frame is
an inference, not an additional observed result.

## Acceptance boundary

The corrected client must register the standard providers successfully and
obtain fresh automation elements before using UIA roles or patterns as an
acceptance result. A retry must remain in the same PowerShell process;
starting a new process repeats the initial loading conditions.

The earlier baseline `Pane`/no-pattern report was also obtained through this
affected harness. It does **not** prove that the old application buttons were
inaccessible, and it cannot independently justify the earlier owner-draw
change. The separately observed empty window caption is a distinct finding.

This report confirms the two controls listed above after client correction.
It does not by itself complete keyboard, screen-reader, all-page, DPI, or
hardware acceptance. No custom application UIA provider or additional build
was introduced for this harness finding.
