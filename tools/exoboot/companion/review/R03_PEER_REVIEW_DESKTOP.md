# R03 desktop presentation delta — independent source review

Reviewer: desktop-services agent. Date: 2026-12-17. Result: **PASS for the scoped source delta; new build and Windows acceptance are not asserted.**

Reviewed the complete `native-ux-fixes.patch` and the adjoining placement, clipping, focus, message dispatch, native list and tray-menu lifecycle paths. No product files were edited, no application compilation was run, and no new-source executable was launched for this review.

## Exact inputs

| Input | SHA-256 |
| --- | --- |
| Complete two-file patch | `20845b9376302ed195ec01b8bd7011bfc4d6f551f67a525b2730dcc8f77d5e9c` |
| Connect `src/app.cpp` | `00b9f2345f019c2e4e03daafe2488c71c587c96292b50449afa84f8252058ed4` |
| Companion `src/ui.cpp` | `cdb9c9c5629bf930b09451d6c1a0bac9eddbae81dab4f87bf56dad9ccb082216` |

## Connect native lists

`body_height()` is nonnegative. The new cap is derived from the current DPI scale and the actual body height, and neither Devices nor History can retain its previous 80/120-DIP minimum when that minimum is taller than the body. The existing `reveal()` uses the native list's full control height, without the ComboBox popup-height substitution. Thus it can align the complete placed list HWND with the functional viewport, allowing the LISTBOX itself to scroll rows rather than leaving rows clipped outside an oversized client.

The original native LISTBOX classes, data, selection handling and service actions remain unchanged. At less than one DIP the list is not placed; the established visibility pass hides it. Subsequent layouts can place it again. No negative height, new allocator, replacement window or repeated data refresh is introduced. A viewport smaller than a text row remains an explicit visual limitation, not a claim of row readability.

## Companion resize and DPI focus

The initial snapshot accepts only a registered control whose exact HWND matches the ID lookup and which is already placed, available, visible and enabled. After layout, HWND identity and availability are checked again. The restore helper refuses a hidden, minimized or background main window and excludes fixed navigation, chrome, quick controls, shade controls and details obscured by another presentation.

Functional focus is revealed through the existing scroll path with a reduced inset only when necessary to fit a control that is no taller than the actual viewport. The helper does not invoke button commands, open routes or submit edits. The existing control `WM_SETFOCUS` path does not activate the Inspector's Open action. `set_scroll()` can synchronously run layout again, but the controls vector and registered HWNDs remain stable; the helper does not retain a destroyed or newly allocated presentation object. The nested `WM_SIZE` caused by `WM_DPICHANGED` remains guarded and repeatable.

Native ComboBox edit-child focus and WebView-owned focus are outside this explicit registered-HWND restoration and are not newly claimed as covered. The existing very-small-viewport behavior also remains bounded by what can physically fit.

## Tray context-menu anchor

The lookup uses the application's own HWND and notification icon ID 1. Only a successful **nonempty** rectangle supplies the anchor; otherwise the existing cursor fallback remains. Coordinates remain signed. Menu creation, enabled action gates, foreground handoff, `TPM_RETURNCMD`, menu destruction, `WM_NULL` and the explicit Open Connect/Exit dispatch are preserved. No additional tray registration, session, USB owner, browser command or preference write is introduced.

The older binary's separate normal-mode probe reached an unusable notification-icon rectangle before any physical click. Its raw rectangle was not logged, so that observation is **not** attributed to overflow, this source change or a product defect. The new Windows harness will record raw HRESULT/RECT/DPI/bounds and verify the exact shell button before acting. Keyboard anchor placement still requires actual Windows qualification.

## Remaining targeted runtime checks

- Native Devices/History lists below their former minimum heights: reachable first/current row, Tab and native row navigation, with no global display-setting changes.
- Companion Inspector Open remains visible/focused after a supported resize; resize alone does not dispatch the action. Hidden, disabled, background and shade cases must not steal focus.
- Actual visible or explicitly opened overflow tray icon: physical restoration, hide, keyboard menu anchor and own Exit. Notifications and real signed readiness require separate evidence and are not inferred from this source review.

No additional source blocker was found in these three changes. Existing R20 files still describe the old binaries; a fresh parent gate is required for this new source.
