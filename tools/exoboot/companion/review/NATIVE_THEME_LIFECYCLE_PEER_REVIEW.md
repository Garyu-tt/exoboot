# Nyx theme/detail lifecycle — independent source addendum

Date: 2026-12-17. Reviewer: desktop-services agent, independently of the new
navigation presenter author. Scope: palette invalidation, tracked detail-window
cleanup and the exact bundled LVGL implementation. Source inspection only; no
compiler, emulator, application or physical-console action was run.

**Disposition: the concrete cleanup finding is closed in the reviewed source.**

## Finding and correction

The bundled `lv_obj_del` and recursive `delete_children` remove a window's
children before delivering `LV_SIGNAL_CLEANUP`. The previous detail hook called
`exo_theme_editor_cleanup` while the dying window remained in `exo_details`.
That callback can reach `local_apply` → `exo_interface_tick` → the renderer when
a theme revision is pending. The new palette renderer enumerates tracked detail
viewports, so the old ordering could read the already-freed content page.

The corrected hook captures the original signal and Back pointer, clears
`close_btn` only if it equals that Back pointer, compacts and zeros the tracked
entry, then calls the existing theme and WLAN cleanup callbacks. It invokes the
captured original signal exactly once afterwards. The retired Back pointer is
only compared, never dereferenced. The original LVGL window cleanup merely
clears its now-invalid header/page/title pointers; it does not delete children
again.

Other tracked detail windows are separate children of the active screen. Direct
window deletion leaves those siblings alive; recursive deletion removes each
entry before owner callbacks can enumerate it. New detail windows are inserted
at the head of the screen's child list, after the persistent presenter was
created. The normal Theme Editor Close path still cancels while children are
alive and clears its editor pointer before deletion. No second cancellation
authority, window recreation or duplicate close action was introduced.

## Palette preservation

The eight presenter style objects have static lifetime and reuse the existing
style-binding registry. The bundled page `STYLE_CHG` explicitly constrains a
non-fitting scrollable to viewport width, confirming why the new restoration is
needed. Palette refresh captures scroll offsets, updates existing styles,
invalidates them, reapplies the 1040-pixel native logical content width and
restores the surviving detail scroll positions. It preserves the original
callbacks and page objects; physical touch/gamepad acceptance remains pending.

## Reviewed fingerprints

```text
e58a067c51199f765c28558a7da580732dc2e9ba54168909808939dbaf015d78  nyx/nyx_gui/frontend/gui.c
b0b6cc91bcc92e2abd485f506e929c2b6cfad8a83d85fa6859cd01f200dd2b8e  nyx/nyx_gui/frontend/shared_navigation.c
5c7fa2cf37d12c45b2919b929f1e42a3a5dc030ddcf024db5e911ae8175cc4c1  nyx/nyx_gui/frontend/shared_navigation.h
```

Firmware paths refer to the isolated sibling `exoboot-integration` checkout.
This addendum supersedes the earlier presenter report's `gui.c` fingerprint for
this narrowly reviewed cleanup change.
