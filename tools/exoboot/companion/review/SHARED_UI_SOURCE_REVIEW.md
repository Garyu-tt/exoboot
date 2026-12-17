# Shared three-column UI — source review

Date: 2026-12-17. Reviewer/author: `native_ui`. This is a source review of the unfinished integration branch, not an executable or physical-device acceptance result.

## Frozen files

| File | SHA-256 |
| --- | --- |
| `src/ui.cpp` | `97f98aea924e8be5a47068934dfb9e99695ce576bf7f5a7c4e88c6b3dc4de389` |
| `include/companion/ui.hpp` | `177ef2ffe396a7423f22660dc93374ff8ef93eb55f496e11a6002e0b5e7424f6` |
| `docs/USER_GUIDE_RU.md` | `4860b1b092d63b15975241a069106142b793924ba3e7511accaafa668af59e52` |
| `docs/USER_GUIDE_EN.md` | `03cf5d3d14410c3435c22ea72cb7bdfcbfc7ca7659ec0e0f1e89bad9a2b455e1` |

The UI uses the parent-owned `shared/exo_ui` registry, router, theme and setup schemas. Their independent review and server-build gate are separate.

## Implemented boundaries checked in source

- Three permanent columns, five evenly arranged current-context root buttons, hierarchy lists and a flexible functional panel. The actual Exoboot roots are Home, Boot, Device, Connections and Settings. Exoboot/System Setup belongs under Settings; Zephyr is a shared context alias rather than a recursively created window. Route parents come from the registry, not a path-prefix assumption.
- At most five visible middle navigation/quick controls: four hierarchy entries plus the contextual Guest or Theme Sync checkbox, or five entries when no quick checkbox applies. Native buttons, checkboxes, lists, edits, combos and trackbars retain their standard control classes. Current source icons come from `assets::MenuIcon`, with no icon background tiles.
- Right-column controls use adaptive action rows and a scrollable viewport. Middle quick controls and all five roots are independent of right-column scrolling. WebView bounds follow the right viewport and it is hidden outside IPMI and during an access-mode transition.
- Keyboard routing uses the common input intents. F6 cycles the three columns, Ctrl+1…5 chooses a root, Alt+Left goes back, and Tab can scroll an offscreen logical control into view. XInput is loaded only from the system directory and sampled only while the app is the foreground, visible, enabled window. Initial held buttons are sampled without activating a function. No gamepad output or console action is generated merely by focusing a control.
- Manual update consent uses native checkbox `2403`, the exact requested Russian warning, and a separate explicit Install action. Checkbox changes do not install. There is no additional Install confirmation dialog. The install handler retains connection, owner/access, archive validation, consent and capability gates; the backend remains responsible for immutable archive/session binding and native A/B transaction verification.
- Theme mutation arguments include the owner epoch/revision actually displayed, followed by the payload. The editor supports original hue presets, explicit field preview, save/cancel/restore and read. It applies no optimistic console palette. A synchronized palette must belong to the current nonzero host session and must not be used during a Guest transition.
- Parameter controls are generated from the shared feature descriptor and accept only an observation for the current stable feature ID and host session. Boolean, integer/range and enum inputs use native controls. Schema validation precedes the explicit Apply action. Native-confirmation-only (`LOCAL`), action and text writes stay unavailable through this scalar remote editor.
- `UiThemeRendererFields()` advertises only the desktop renderer fields actually applied: palette colors, dark appearance, animation time, reduced motion and graph line/fill. Dynamic font, wallpaper, opacity and layout metrics are not claimed as implemented desktop renderer capabilities. Windows high-contrast and reduced-motion preferences retain precedence.
- All charts use received finite measurement samples; empty observations do not produce a sample graph. New providers, owner-theme support and Zephyr availability remain probe-driven rather than inferred from a menu entry or local color scheme.

## Parent-review corrections

### UI-SHARED-01 — draft loss on a foreign owner revision

The first implementation cleared a pending draft whenever the owner version changed. That change could belong to another editor, and a successful same-value parameter write could instead leave the draft marked dirty because its owner revision did not change.

The parent added per-session `theme_write_receipt` and `parameter_write_receipt` counters, incremented by the service only on its verified own success path. The UI now captures the corresponding counter, host session, displayed state revision and draft edition at dispatch. Only a greater own receipt in that same nonzero host session may consume the sent draft. A later local edit has a different edition and survives a delayed receipt. An idle/conflict update without that receipt releases the pending state while retaining the draft and displayed CAS version until an explicit read. Session/access changes and explicit reads retire receipt bindings. A reset to zero is not treated as an acknowledgment.

Source review covers these branches; no synthetic runtime success or conflict result is asserted here.

### UI-SHARED-02 — caption hit testing over native buttons

The first custom chrome hit test returned `HTCAPTION` for the whole top strip. The current implementation first preserves native border hit testing, converts the point to client coordinates and calls `ChildWindowFromPointEx` before classifying free chrome as a draggable caption. Visible Back/minimize/maximize/close child HWNDs remain `HTCLIENT`. Disabled children are intentionally not skipped, so a disabled Back button is not a drag region.

Microsoft documents the distinct `HTCAPTION`/`HTCLIENT` results and the client-coordinate/skip behavior used by this fix:

- [WM_NCHITTEST](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-nchittest)
- [ChildWindowFromPointEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-childwindowfrompointex)

Physical mouse clicks and caption dragging still require Windows acceptance. UI Automation Invoke alone does not exercise this hit-test path.

## Verification and remaining acceptance

`git diff --check` passed. Declaration/definition inspection found no missing non-inline `UiHost` methods. No compiler, linker, newly built executable, physical-console command, update or USB test was run by this reviewer.

After the fresh R20 gate, server compilation must verify the shared C/C++ boundary and the new native control code. Windows acceptance must verify all roots/contexts, short/high-DPI layouts, actual mouse chrome actions, Tab/F6 and UIA patterns, WebView clipping, gamepad foreground behavior, theme/parameter conflict and acknowledgment behavior, and the manual-risk checkbox with installation disabled in offline QA. Earlier build06 and urgent-hotfix screenshots or receipts do not establish acceptance of this integration UI.
