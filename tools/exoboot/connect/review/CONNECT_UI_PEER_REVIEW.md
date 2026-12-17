# Connect R02 — independent UI and Windows boundary review

Reviewer: native-ui agent; read-only source review. No Connect source was
edited, compiled or executed by this reviewer.

Reviewed inputs in `exoboot-visual-r02/tools/exoboot/connect`:

| File | SHA-256 |
| --- | --- |
| `src/app.cpp` | `079143f23097f95a240534adae89df9d0bcf59e72c768e2ebb5637a74384e35d` |
| `src/windows.cpp` | `393fe7090ac268a9970f47c7e8eca8617ae9a98adb3ae8dce73e705aebfa9b22` |

The shared painter is the reviewed opcode-corrected version
`7404f46d8418ea329212b7ff99e0b678e35ec8df7dac24d9c065ee014367bcf9`.
Core reduction/open-intent predicates were read only where needed to assess
UI calls; this does not replace the separate core review.

## Findings

**CUI-01 — short work area can overlap controls (closed by source reread).**
The original reviewed `WM_GETMINMAXINFO` enforced 620 DIP height independently of
the monitor work area. Maximization is bounded to that work area, while
`layout()` retains fixed y positions and minimum detail heights without a
scroll/reflow path. With a 540 DIP client height, Home detail occupies
y432–476 and the actions y454–498. Settings note occupies y456–518 and
Help y454–498. At common high DPI settings, the useful work area can be
smaller still. This is a source-demonstrable overlap/reachability issue,
not an assertion that a runtime screenshot was taken. Owner and root were
notified. No further blocking lifecycle issue was found in that revision.

### Closure: scoped viewport delta

Independently reread final `src/app.cpp` SHA-256
`e57fa411eb61bb0509918e3f7a7f62453a8745a354324794373d0ef9f0cb00ca`.
`src/windows.cpp` remains at the hash above. This is a source-only closure;
actual Windows qualification is still required.

The body now places measured text and actions sequentially, scrolls within a
fixed header/nav/footer viewport and clips native child regions at that
viewport. Actions and Theme/Language reflow when width is constrained. The
right scrollbar lane is separate from content bounds. Initial, minimum,
DPI-change and flyout dimensions are bounded to the monitor work area.

Combo popup creation height is excluded from scroll extent and focus reveal;
the native dropdown remains a separate popup. Controls clipped out of the
body retain native visibility/tab-stop semantics. Their focus subclass posts
a deferred reveal, which checks the still-current HWND focus and current
placement without dispatching an action. Wheel/page movement, clamped thumb
drag, capture loss/cancellation and resize cleanup were read. The observer,
HTTP, authorization and Open-intent behavior are unchanged. No new blocking
defect was found in this delta.

## Paths inspected

- The observer is owned once per App. Configuration changes invalidate
  pending intent and stale results. Stop clears the posted-to HWND, sets the
  stop flag, wakes and joins the worker before window/object destruction.
  `WM_NCDESTROY` retires `GWLP_USERDATA` and the stored window handle.
- Normal tray, flyout and main window reuse the same live state and observer.
  Flyout dismissal cancels pending Open. Ordinary window close hides only
  when a tray exists; offline close terminates. Minimize/maximize restore
  the normal panel before applying their window action.
- Opening a browser requires an explicit action followed by another
  observation whose ticket, configuration, endpoint, epoch and current
  eligibility match. Guest/offline/configuration changes invalidate that
  operation. A balloon click opens Connect, not an unverified browser URL.
- WinHTTP uses the numeric loopback address and fixed status path, no proxy,
  no redirects/cookies/implicit authentication, bounded headers/body and
  timeouts. Handle wrappers close all read-path resources. The elapsed
  checks are between synchronous calls; they are not a hard total-time
  guarantee for SetupAPI or an unresponsive OS driver.
- Discovery reads bounded SetupAPI metadata and never opens a USB transport.
  Preferences and current-user autostart are distinct from credentials.
  Offline preferences do not read/write persistent settings; autostart
  mutation is explicitly gated; malformed preferences fall back to Guest.
- Direct2D target recreation, factory/painter ownership and native HICON
  replacement are balanced in the inspected paths. Native control messages
  have a C++ exception barrier. Source presence does not establish live
  Toggle/Invoke, GDI alpha or DPI behavior.

## Qualification boundary

This review is source-only. It does not qualify Windows UIA providers,
multi-monitor flyout placement, keyboard reachability, native dropdown
painting, notifications or screenshots. Push buttons share custom flat
painting; checkbox/combo rendering remains native in this revision, so this
lifecycle review alone does not establish complete visual parity with
Companion's shared semantic controls. Physical Switch, owner authentication
and firmware qualification remain outside this observer review.
