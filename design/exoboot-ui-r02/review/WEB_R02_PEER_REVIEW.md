# Web R02 independent source review

**Disposition: source pass after the focused fixes below.** No remaining
blocking source issue was identified in the reviewed delta. This is not a
browser, compiler, device or timing result; this reviewer executed no tests and
made no Web product-source changes.

The isolated tree is `exoboot-visual-r02`, based on
`46b741f4f51efd6525c22e1aa53caa2538a34815`. Scope: complete `navigation.js`, the
`console.js` / `telemetry.js` diff against that base, their surrounding lifecycle
code, route metadata and relevant HTML/CSS structure. Existing WebSocket input
release/one-credit behavior was read as contract evidence, not modified.

## Closed findings

1. **Gamepad re-entry could activate a held button.** The original polling
   branch reset the previous-button state while the document or KVM owned
   focus. A held A/B could consequently appear as a new edge when interface
   focus returned, including on a confirmation control. The fixed source
   disarms on window blur, visibility loss, KVM `focusin`, pagehide and gamepad
   identity/connect/disconnect transitions. It requires A/B/D-pad neutral
   before accepting another edge. Immediate `focusin` disarming also closes
   the ownership transition shorter than the 50ms polling interval. Repeat
   remains confined to D-pad directions; activation remains edge-triggered.
2. **Asynchronous power confirmation needed full revalidation.** The new
   Promise-based dialog permits session events while open. After acceptance,
   the fixed handler rechecks the captured socket, generation and epoch plus
   readiness, pause, current frame, pending and sent state before queueing.
   It retains the existing single-send credit path and does not retry commands.
3. **Mobile Back lost a non-first selected row.** Focusing the first row
   triggered its preview handler and overwrote the route/scroll selection.
   Back now focuses the remembered row, with a first-row fallback. Root-to-list
   F6/Right use the same selection rule.
4. **Existing browser regressions referenced the old layout/dialog.** The
   control and power browser fixtures now navigate to the canonical route
   before interacting, and power checks use the custom Confirm/Cancel controls
   rather than native `window.confirm`. Existing assertions were retained.

The new visual browser fixture is synthetic: a fresh browser/profile with
headless focus emulation and the existing fake session/gateway only. Its source includes the held-A re-entry,
fresh A, selected-row Back, custom cancellation and one-shot fake power path.
Source inspection does not establish that these fixtures have passed.

## Route, overlay and input review

Five root entries and twelve legacy page identities come from the generated
route inventory. Focus and mouse hover update local selection/Inspector/hash
only; they do not call a new command implementation, provider mutation or
fetch. Unsupported routes explain their actual dependency. Per-root middle
scroll and per-route Inspector scroll are saved/restored. Pane visibility does
not recreate its device or settings owner.

The four-section drawer keeps the shell objects alive and marks the shell
inert while open. Close restores a still-connected focus identity without
clicking it. The drawer's explicit route buttons close first, then navigate.
The modal power dialog starts on Cancel, resolves cancellation on Escape or
pagehide and does not allow two simultaneous resolver owners. Gamepad navigation
targets local focusable controls; it does not generate KVM protocol input.

View/context changes and modal opening publish the existing control-release
event. The console clears local held keys/pointer/control intent; the existing
next plain WebSocket credit releases browser ownership on the server. Frame
blur, window blur, hidden documents and pagehide retain their release paths.
The new key handler excludes editable controls and the KVM frame, preserving
their input handling. No second network worker or device-key copy was added.

## Telemetry and rendering review

The telemetry change affects localization, canvas destination-size/DPR drawing
and palette roles. Existing schema validation, cached gateway reads and history
limits remain: at most 31 metrics and 60 observations each. `ResizeObserver`
disconnects before rows are cleared. Hidden zero-width canvases return before
resizing; visible canvases use CSS width, a fixed 60px logical height and a
capped DPR. No current sample is fabricated when the owner reports unavailable.
Theme/language events redraw presentation without setting device sampling or
configuration. Physical frame time, font consistency and hardware values are
outside this source pass.

## Initial reviewed SHA-256

Paths below are relative to `tools/exoboot/web/` unless marked as tests.

| File | SHA-256 |
| --- | --- |
| `navigation.js` | `4348f1de61ff8fbee555f22b1f4587df54fbae5377cf37e272493f835efb6265` |
| `console.js` | `0d9e0ce17feb42a629fc6a40cb11a78cf8fcf22bcba694c95ecb923bba27d904` |
| `telemetry.js` | `49398c315ef454a23c288f5671d893b802298496a11fcf00955a1d0b952a7a87` |
| `routes.js` | `4807ccddec4af3b15dc3da80cd1cd33c7bee8466044665bb77652b3af2c494a9` |
| `index.html` | `f2cb066a117fde30f68638cae1d8ede9c7859f02fe5d1e9508cd7db0fcc7d75f` |
| `tests/exoboot_web_control_browser.py` | `69d6e7e2168f1589a9b0ca71ac0db25bf5fe56967355ad23bb00eae7afa1683d` |
| `tests/exoboot_web_power_browser.py` | `c570cf268123eba34d33cea6a8801ec1196bde395aacd70176009344d67c0544` |
| `tests/exoboot_visual_browser.py` | `ab70b4fcc25fdc769d10d82ee7a361e61ddba26bae687a28838e2b691001f816` |

The parent owns the final gate and subsequent bounded synthetic browser runs.
This review does not authorize interaction with a physical console.

## Final namespace and narrow-layout addendum — 2026-12-17

**Disposition: final scoped source PASS.** Re-read the final generator,
template/generated page, navigation and modal lifecycle, console/telemetry
changes, narrow-layout CSS and corresponding fixture assertions. No remaining
blocking defect was found in this delta. No Web product source was changed by
this reviewer. Browser execution and its current result receipt remain owned
by root; this addendum is not a new runtime or hardware result.

The actual DOM-ID collision is closed at its source. `generate_design.py`
prefixes inline SVG IDs with `exo-icon-`; the static template and dynamic
`icon()` helper use matching fragment references. The source inventory contains
175 unique document IDs, 114 namespaced symbols and 17 resolvable static icon
references. `language`, `disconnect`, `pause` and `payload` resolve to their
intended `select`, `button`, `button` and `dd` elements. The fixture now checks
unique IDs and actual element types before exercising visible Disconnect.
This preserves the original asset identities outside the embedded DOM namespace.

The reviewed navigation keeps per-root middle scroll and a separate
`detailScroll` map keyed by canonical route for the Inspector. Restoring a
different root does not save the former Inspector offset under the new route;
the remembered row is selected before its detail offset is restored. Hover
and focus retain presentation selection and the existing conservative input
release event, without introducing a device command or settings owner.

Gamepad neutral re-arming remains in force for blur, hidden documents, KVM focus,
device identity/connect/disconnect and pagehide. A/B remain rising-edge only;
D-pad repeat does not become command repeat. Drawer focus restoration checks
that the former element still exists. The post-confirmation power admission
still validates socket identity, generation, epoch, ready/pause/frame and
pending/sent state before the original one-shot credit path. The actual console
and telemetry source hashes are unchanged from the earlier pass.

The mobile root rail is now 88 CSS pixels wide. Its labels have bounded width,
normal wrapping and a defined line height; the 390px Russian fixture also
requires the measured text to stay within its own tab on a single line. This
addresses the concrete narrow-label readability risk without changing route
or protocol logic. Source inspection alone does not establish that rendered
text fits; root owns the actual Chromium re-run for this final CSS fingerprint.

`evidence/web-final-source-review.json` stores the exact file hashes and the
static DOM inventory. The table below supersedes the initial fingerprints for
the final scoped pass; it does not rewrite the chronology above.

| File | Final SHA-256 |
| --- | --- |
| `tools/design/generate_design.py` | `32f09b0517a45f4d4faba269df02cac990a5d6183dadf6a3361ab21d31c3e7dd` |
| `design/exoboot-ui-r02/web/index.template.html` | `e9040873e8199900c3d3b648250b80f7d37a7d7c137ccd515a5f38248be422d0` |
| `design/exoboot-ui-r02/generated/sprite-inline.html` | `d8cc707c2c4ccad7cd48c5a892a397e18db8beb75b28bbd13aa92e51e0a2098d` |
| `tools/exoboot/web/index.html` | `750cf12f89c784662011fb89e3ae1191f962895114db9a2b0a3b74e0bb6e169d` |
| `tools/exoboot/web/navigation.js` | `bad9ba384ce30bb38e3fbf57f91cfc423955ad64ac31fcfd7ea10f0687b8607d` |
| `tools/exoboot/web/console.js` | `0d9e0ce17feb42a629fc6a40cb11a78cf8fcf22bcba694c95ecb923bba27d904` |
| `tools/exoboot/web/telemetry.js` | `49398c315ef454a23c288f5671d893b802298496a11fcf00955a1d0b952a7a87` |
| `tools/exoboot/web/routes.js` | `4807ccddec4af3b15dc3da80cd1cd33c7bee8466044665bb77652b3af2c494a9` |
| `tools/exoboot/web/console.css` | `2332c459281870a1f1a9c69ae647ba058e46596fc9b6737ee2630e9d61280cee` |
| `tools/exoboot/web/tokens.css` | `722a1b51274a2c286f98a73585df27d6828d7cb5efe44dc380f6785181e7e7d1` |
| `tests/exoboot_web_control_browser.py` | `69d6e7e2168f1589a9b0ca71ac0db25bf5fe56967355ad23bb00eae7afa1683d` |
| `tests/exoboot_web_power_browser.py` | `c570cf268123eba34d33cea6a8801ec1196bde395aacd70176009344d67c0544` |
| `tests/exoboot_visual_browser.py` | `22be5bb6b174741af03123b4a34ab515409cf08bce1b3d4c156654c5a97e143e` |
