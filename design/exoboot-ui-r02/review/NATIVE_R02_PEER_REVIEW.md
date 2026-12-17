# Native R02 independent source review

Reviewer: desktop-services lane, independent of the Nyx/vector-cache author.
Scope: the R02 diff in `nyx/nyx_gui/frontend/gui.c`, complete
`design/exoboot-ui-r02/native/vector_cache.{h,c}` and `zephyr_view.{h,c}`,
its Makefile addition and synthetic test source. Existing LVGL deletion/image
decoder and native route/capability/focus helpers were read as contract evidence.

**Result: no remaining blocking source defect found in this scope.** This is not
a build or runtime result. No compiler, fixture executable, hardware operation
or physical-console input was executed for this review. No product source was
edited by this independent pass.

## Drawer lifecycle and input

`_exo_drawer_open` requires the actual live header hit; a modal or fullscreen
owner cannot be bypassed. The scrim owns input above the original screen, and
the drawer does not recreate the underlying routes, selected rows or drafts.

Close copies the previous close/focus identities and coordinates before deleting
the scrim. `_exo_drawer_signal` clears presenter pointers and its own close target
before invoking the original signal. The earlier close identity is looked up in
the current object tree before use; focus additionally passes selectable and
live-hit checks. It restores identity without synthesizing an activation, and
blocks the still-held gamepad press.

`lv_obj_del` / its recursive `delete_children` cancel object animations and reset
active input objects. The drawer uses an existing bounded LVGL animation with no
deferred activation callback. There is no separate timer retaining the deleted
panel. The status task sees a null drawer status after cleanup.

Folder/row/page callbacks that rebuild their own content or delete the drawer
return `LV_RES_INV`; persistent group/back controls return `LV_RES_OK` after
rebuilding only their content. Dispatch copies the action before deletion and
uses the original surviving root-row callback. ISO/disk callbacks run only after
the intended native page is active and no detail/modal obscures the target.
Ordinary close dispatches no device or settings action.

## Vector ownership and alpha

The new decorative object draws no default filled icon tile. Each draw obtains
a final-size raster keyed by immutable asset identity, size and current color.
The descriptor is stack-local and used synchronously by `lv_draw_img`.
`lv_draw_img` consumes the direct data pointer and closes its decoder before
returning; it does not retain this stack descriptor or borrowed cache pixels.
The existing `lv_color32_t` layout is little-endian BGRA, matching the raster's
straight-alpha `0xAARRGGBB`. Alternate-depth drawing converts RGB and opacity
explicitly. Main-menu recreation closes a live drawer before clearing the cache.

The raster's side/shape/command/edge/subdivision bounds cover allocations and
indexes. Each crossing comes from one bounded edge; 4×4 coverage uses one bit
per sample and merges round-stroke coverage before alpha composition. Nonzero
winding handles opposite-winding holes. Scratch memory is freed on failure and
success, and a geometry failure clears valid-sized output. Invalid dimensions
or capacity return before writing caller memory.

Cache insertion checks the budget before subtraction, evicts only owned pixel
buffers, accounts for exact allocated bytes and resets stamps on clock wrap.
Its borrowed lifetime is respected by the GUI. Allocation failure omits only
the decorative raster; the existing text/route remains present. This review
does not infer physical frame time or antialiasing acceptance from those bounds.

## Provider and surface boundaries

The four view groups borrow existing five-folder provider descriptors and leave
opaque action IDs intact. Registered non-core modules are included rather than
an allowlist of two names, while the recursive Exoboot alias is excluded. Native
dispatch still passes the existing capability catalog. Unknown third-party
actions do not become authorized merely because their labels are visible.

The runtime view accepts only an existing visible/enabled Guest or Native-OS
runtime and returns its existing rectangle. It does not create a Preboot runtime,
own the Capture+HOME chord, register an OS input reader or claim an installed OS
renderer. Native drawer quick actions use original menus; unavailable live Wi-Fi,
ASMODEUS, Bluetooth, audio/display remain declared unavailable.

## Evidence and qualifications

Reviewed Nyx GUI SHA-256:
`6f92ba522bfc97d282ac4b02ad4a01d33106fbb6ef4bf6c276647a9ecb19a3b6`.

Reviewed raster SHA-256:
`5f983ac08181c50f413e59f43b722bd53018988d71c7a69195d5c0764d68a612`.

Reviewed view SHA-256:
`07e1642b62306512ee28b30e2ce81c8b98d4fa9db74d7c56e0d9d4f734d98363`.

The author freeze manifest records the earlier 114-asset vector dependency.
Current shared `generated/vectors.h` is the 118-asset append-only version
`5238322e50bbb930330b57d60d9202f0a74f6fa1ca449c8c3a93fb0edf49ad87`.
Existing IDs are unchanged; aggregate R20 must record the actually consumed
header. This is an evidence-refresh item, not a newly discovered runtime defect.

The author subsequently refreshed that dependency inventory to the actual
118-asset header. Updated manifest SHA-256:
`74fd617882e857c09b4045483924df76f499e4e5fcdc4922685aa2330149d512`.
All eight owned native source hashes remain unchanged; this evidence item is
closed without another code change or executable run.

The inherited 32px header / 30px Zephyr button remains below the shared 44px
general target recommendation and is already disclosed by the author. The
synthetic fixture does not substitute for native Cyrillic coverage, touch,
controller/modal transitions, memory/performance or real-display validation.
