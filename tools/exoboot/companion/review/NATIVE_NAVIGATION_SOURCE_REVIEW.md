# Native Nyx canonical navigation — source review

Status: implementation saved and frozen for independent R20 review. This is a source inspection record, not compilation, emulator, Windows, touch, Joy-Con, or physical-console acceptance.

## Reviewed files

Firmware integration checkout: `../exoboot-integration`.

| File | SHA-256 |
| --- | --- |
| `nyx/nyx_gui/frontend/gui.c` | `e58a067c51199f765c28558a7da580732dc2e9ba54168909808939dbaf015d78` |
| `nyx/nyx_gui/frontend/shared_navigation.c` | `b0b6cc91bcc92e2abd485f506e929c2b6cfad8a83d85fa6859cd01f200dd2b8e` |
| `nyx/nyx_gui/frontend/shared_navigation.h` | `5c7fa2cf37d12c45b2919b929f1e42a3a5dc030ddcf024db5e911ae8175cc4c1` |

The `gui.c` snapshot also contains the separately reviewed owner/theme work. This adapter preserves that initialization, renderer attachment, cooperative tick, theme-editor cleanup, and write admission gate. The parent owns the Makefile addition and canonical core mirror.

## Actual wiring

- `exo_shared_nav_attach` borrows the single registry, router and access context from `interface_owner`; it creates no second registry, navigation authority, theme state, or provider.
- The registry supplies the five Exoboot roots Home, Boot, Device, Connections and Settings. The same presenter handles the five Zephyr roots and the Exoboot context alias. Parent relationships come from descriptors, including `exoboot/system` below Settings; no path-prefix inference is used.
- `exui_arrange` defines three persistent columns below the existing 32-pixel status strip. Five native root buttons divide the rail height. Icons use the actual existing `menu_icons.h` renderer and have no decorative background tiles.
- The middle hierarchy owns five reusable button objects. Its native `lv_page` scrollable exposes additional canonical ordinals to touch and D-pad. Back is a separate status-strip action. A drag is retired with `lv_indev_wait_release` and reset before a button is rebound to another route, so its old release cannot activate the replacement route.
- Route identity, selected child, focus region, bounded unique history, context memory and detail scroll live in the common router. Context aliases are opened through `exui_open`; the presenter does not recurse or manufacture a second view instance.
- The original 17 native tab IDs and page objects remain intact. Exact legacy routes select their original page and callbacks. Boot, control, storage, USB, power and setup entrypoints are retained. The generic detail is a sibling viewport, not an additional tab/MEAPI page ID.
- Registered `exoboot.setup` features reveal the existing native setup panel and original control through `exo_setup_reveal_feature`; revealing a setting never invokes it. Theme Editor activation uses the original editor and its existing owner lease, save, cancel and cleanup paths.
- A route without a native renderer remains explicitly unavailable. Zephyr runtime state comes from `exui_read` of its registered provider. A menu/context switch does not imply or launch a running OS.
- Existing migrated detail windows occupy the right viewport and keep their original callbacks, confirmation dialogs and cleanup. Full-screen legacy modal tools retain their original modality.

## Findings corrected during this pass

| Finding | Source evidence and correction |
| --- | --- |
| Nested tab selection could be overwritten | `lv_tabview_set_tab_act` calls the load callback before committing `tab_cur`. The observer now updates the common router only; the cooperative tick renders after the outer tab operation commits. Presenter-originated tab selection is protected by `rendering`. |
| Partial allocation could damage the old tabview | The adapter allocates its own rail, hierarchy and sibling generic viewport before changing existing geometry. On failure it deletes only those new presentation objects; the old sidebar is created as fallback. No native tab is appended or reparented. |
| Arbitrary module labels could overflow a formatting buffer | Boolean, enumeration and text observations are passed directly to LVGL labels. Integer formatting preserves the complete signed 64-bit value, including the minimum value. Units are copied to a bounded buffer. Existing `s_printf` precision syntax is not treated as a truncation bound. |
| Negative scroll state could fail shared serialization | Captured scroll offsets are clamped to zero; restored positions are clamped to the actual page range. |
| Folder children beyond the first visible group lacked touch reachability | Five reusable rows now live in a native draggable page with a proportional scrollbar. Native scrolling and D-pad use the same full child ordinal. Only five hierarchy rows are instantiated. |
| Long generic descriptions could overlap observations/actions | Generic labels and the optional Theme action are laid out sequentially using their measured heights; content height is updated for native scrolling. |
| Theme invalidation could erase legacy horizontal scroll | The bundled `lv_page` resets non-fitting scrollable width on `STYLE_CHG`. Palette refresh now preserves current scroll, reapplies original logical widths after style invalidation, and restores detail-window positions without recreating tools. Original pages retain vertical autofit. |
| Narrower right viewport could hide legacy controls from gamepad navigation | The existing D-pad reveal was vertical only. Horizontal reveal is now enabled only for a live scroll page wholly in the new right viewport. It preserves ancestor clipping and final live-hit checks. At the horizontal edge, existing spatial focus can return to the middle column. Left-stick pointer behavior, native seeding, activation and full-screen legacy dialogs are unchanged. |
| Cleanup could render through a dying detail window | Independent lifecycle review found that LVGL has already deleted a window's children when `LV_SIGNAL_CLEANUP` reaches the wrapper. Theme cancellation may synchronously render a pending revision. `_exo_detail_signal` now captures the original signal/back identity, removes the dying entry and clears `close_btn` first, then calls the existing theme/WLAN cleanup sequence and original signal. The palette callback therefore cannot enumerate that window's freed content. |

## Review boundaries

Source inspection covered the adapter, its `gui.c` hooks, the actual bundled LVGL page/tabview/indev/container implementation, shared core/catalog contracts, and the exported setup/theme entrypoints. `git diff --check` completed without whitespace errors. No compiler or application build was run for this pass.

The parent independently reread the complete presenter and its horizontal-reveal/palette hooks. An additional desktop-services lifecycle pass found the cleanup issue recorded above; the final scoped correction changes only cleanup ordering. That reviewer reread the final `e58a067c...` snapshot and closed the finding in `review/NATIVE_THEME_LIFECYCLE_PEER_REVIEW.md`. Compilation and runtime checks remain pending.

Original forms retain their measured logical width of 1040 pixels inside the narrower right viewport. Horizontal touch scrolling and scoped D-pad reveal provide access; this does not claim that every old form has been responsively rewritten. Native firmware labels remain those of the existing English interface; the Companion renderer retains its own RU/EN localization.

The installed physical firmware revision remains unknown. Successful source integration does not establish that the owner's console exposes these providers or has loaded this adapter.

## Remaining runtime acceptance

After aggregate R20 and server compilation: verify startup and all original native routes; context switching Exoboot → System → Zephyr → Exoboot; repeated aliases and Back without duplicate views; all five middle rows and touch paging; held drag/confirm release; D-pad horizontal reveal and return to the middle column; scroll preservation across palette events and setup reveals; migrated detail close/cancel and full-screen modal isolation; unavailable provider observations before OS startup. Those checks are pending and are not reported as passed here.
