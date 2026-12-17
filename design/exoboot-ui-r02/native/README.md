# R02 native presentation layer

This layer is based on Exoboot's public five-root branch at
`46b741f4f51efd6525c22e1aa53caa2538a34815`. It does not depend on the separate
unpublished Companion/firmware interface integration. The original SVG source is
the R01 asset commit `cf9ff9b9ada756b3314d289116637a037e3af9f6`; per-asset hashes and
licenses are in `../generated/vectors.manifest.json` and
`../../exoboot-vector-r01/LICENSES.md`.

## Nyx

`nyx/nyx_gui/frontend/gui.c` keeps the original seventeen route IDs and callbacks.
Its five root hit regions now cover the complete available rail height, with a
large centered vector icon and a label below. The middle list retains its
separate press/focus preview and click/open handlers. Each row has a title and a
single truncated native description; the right Inspector retains the
complete native explanation. Merely moving focus never calls a service action.

The original Exoboot double-chevron SVG and actual firmware version appear in
Home. The top bar displays the existing sampled clock, temperature, battery and
USB-service state. Wi-Fi, Bluetooth and IPMI placeholders do not become online
because an icon or saved profile exists. The existing native theme remains the
owner; default palette, icon sizes and motion timing come from the generated
shared tokens. This change does not add a second theme store or owner protocol.

The Zephyr button opens a top drawer over the existing screen. An opaque input
scrim prevents clicks reaching the underlying route. Ordinary closing deletes
only the drawer and restores the previous live close/focus identity. It does not
reload the screen, reconstruct the selected row, reset scroll, save a draft, or
dispatch an action. Existing modals retain ownership: the header must pass the
normal live-hit check before the drawer can open. Opening has an optional bounded
LVGL slide animation; object deletion cancels it through LVGL's existing cleanup.

The drawer's four presentation groups map to existing static descriptors:

| Group | Existing module / folders |
| --- | --- |
| System | `system`: Hardware, Diagnostics, Power |
| Modules | All registered non-core modules (currently `virtual-media`, `asmodeus`); each retains its five original folders |
| Connections | `connectivity`, `meapi`; each retains its five original folders |
| Settings | `system`: Display / Audio, Settings |

There is no recursive Exoboot entry or Back/Exit **menu item**. Back and Close are
ordinary controls outside the four-group navigation. At most five folder/leaf
rows appear at once; the model supports bounded pagination for the existing
maximum of 32 provider leaves. Missing providers remain unavailable. Selecting a
known native action passes through `exo_zephyr_native_route` and the original
native route callback. ISO/disk inspection also uses its existing callback, only
after the native route and modal guards succeed. A Power row opens the existing
Power page; it does not directly restart or shut down a console.

New registered modules are included automatically in Modules. The adapter
excludes the core `system`, `connectivity`, `meapi` groups and an `exoboot` alias
from that list; it does not change registry admission or provider ownership.

Quick access opens the existing brightness/appearance, connectivity, and
management settings. The status widget copies the current status-task labels and
performs no additional sensor, network or filesystem query. ASMODEUS, live Wi-Fi,
Bluetooth and OS audio/display capabilities are not fabricated by this UI.

## Outside Exoboot

`zephyr_view` is a presentation adapter over borrowed `exo_zs_registry` and
`exo_zs_nav` values. It does not rewrite a provider's five-folder descriptor.
`exo_zp_runtime_page` accepts only an already enabled, visible Guest or Native-OS
`exo_zr` and returns the existing right-third rectangle. The original runtime's
Capture+HOME state machine remains unchanged, including its neutral-arm and
latched-chord behavior. It still rejects Preboot as a runtime context.

An installed OS input/scanout binding is **not present in this branch**. The view
adapter is usable by such a binding, but this source change is not evidence that
an overlay has run inside an OS. No second input reader or compositor owner is
introduced. Similarly, the separate EXODUSx1 frontend exists upstream; its absence
from Exoboot's native provider registry does not imply that project lacks a UI.

## Final-size vector cache

`vector_cache` consumes generated MOVE/LINE/CUBIC/CLOSE commands, not XML. It
flattens curves with a destination-pixel tolerance, preserves aspect ratio, uses
nonzero fills and round stroke caps/joins, and computes 4×4 coverage in each final
pixel. Fill scanlines use bounded heap sorting; strokes visit their segment
bounding boxes. Original brand RGB values remain intact; `currentColor` is part
of the cache key. No older 24px raster is enlarged.

The cache holds at most 40 entries within a caller-selected byte budget (Nyx:
384 KiB). A raster is at most 128×128 pixels; paths are limited to 1,024 commands
and 1,024 flattened edges, with a maximum curve subdivision depth of ten. Scratch
storage is heap allocated per cache miss, bounded to about 60 KiB, and freed
before returning. Pixel output is straight-alpha `0xAARRGGBB`; the 32-bit
little-endian LVGL renderer consumes it directly. Other depths have a scanline
fallback. Borrowed cache pointers survive only until the next cache operation;
the GUI uses them for a synchronous draw and does not retain them in LVGL image
objects. Text and the original route remain usable if an icon cannot allocate.

## Verification boundary

`tests/test_exoboot_visual_r02.c` contains synthetic assertions for nonzero holes,
round caps, fractional coverage, bounds/failure clearing, original brand colors,
all shipped vector assets, cache eviction/tint identity, the four-group mapping,
unchanged five-folder descriptors, unavailable native actions, and the separate
Preboot/OS surface boundary. It performs no hardware or production-client I/O.

As of this source handoff, **compilation and test execution have not run**. After
the owner's source-review gate, the intended host command is:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror \
  tests/test_exoboot_visual_r02.c \
  design/exoboot-ui-r02/native/vector_cache.c \
  design/exoboot-ui-r02/native/zephyr_view.c \
  -o /path/to/isolated-artifacts/test_exoboot_visual_r02
```

Nyx's Makefile links only these two presentation objects through the new VPATH.
No boot, transport, hardware, runtime-lifecycle or provider implementation is
modified. Native on-device visual quality, frame time, modal transitions and
actual controller/touch behavior require subsequent execution evidence; they
are not claimed from source review.

The inherited header is 32px high, including a 30px Zephyr button. That legacy
constraint does not meet the shared 44px general touch-target recommendation.
Changing the viewport and all native dialog/header geometry requires a separate
visual/input review; this patch does not claim that limitation is resolved.
