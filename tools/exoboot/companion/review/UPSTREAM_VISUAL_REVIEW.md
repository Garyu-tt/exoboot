# Upstream visual assets and grouped UI: focused R20 delta review

Date: 2026-12-17. Reviewer: desktop-services agent. The UI implementation was
written by the native UI agent and independently read here. The asset extraction
tool was written by this reviewer and is also subject to the root's aggregate
review. No application compilation or physical-device operation was performed
by this reviewer for this delta.

## Exact visual source inputs

The copied Exoboot source is pinned at
`fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781`. The original Obsidian token header,
symbol definitions and descriptors, two bitmap icons, procedural brand source,
sidebar registry, font configuration, and GPL license are preserved under
`resources/upstream`, with byte counts and SHA-256 provenance.

The git tree contains symbol descriptors but not the corresponding glyph pixels.
This distinction was reported before implementing an atlas. The root obtained
the official Hekate 6.5.5 / Nyx 1.9.5 `res.pak` and compared the symbol source
files against Exoboot: all three descriptor files and the symbol definitions
match exactly. Those release versions also match Exoboot's `Versions.inc`.
The transferred resource pack was independently checked at 405,504 bytes and
SHA-256 `3570aa7a28b6c7cc3bd1003f3e0aa6e3ef58064da9708717b18ab1e178f959bc`.
Its external-release provenance is recorded separately from git source files.

The generator selects the original 8-bpp, 30-pixel symbol data, maps names using
`lv_symbol_def.h`, preserves BMP alpha and row direction, and extracts the exact
double-chevron strips from `render_static_bootlogo`. It does not substitute a
similar glyph library or infer icons from stale Unicode comments.

## Verification performed

- Parsed and validated all 50 actual symbol descriptors, the original resource
  base `0x14200`, and the final symbol endpoint `0x1D8B4`.
- Checked the original BMPs' 192-by-192, 32-bpp layout and preserved their actual
  fourth-byte alpha. The ordinary image viewer ignored this legacy BMP alpha;
  the extraction explicitly retains it.
- Derived the original brand at 133 by 100 pixels with 6,800 opaque pixels.
- Generated 18 masks totaling 98,368 alpha bytes, with a provenance entry and
  alpha SHA-256 for each mask.
- Ran the generator's `--check` mode against the complete pinned inputs. It
  reproduced generated C++ data, the executable ICO, and provenance byte-for-byte.
- Independently decoded the ICO directory and all seven embedded PNG frames at
  16, 24, 32, 48, 64, 128, and 256 pixels. Checked entry bounds, 32-bit RGBA,
  transparent background, the original accent `65CFFF`, and every frame's alpha
  and PNG SHA-256 against the manifest. The generated ICO is 5,270 bytes.
- Executed the same icon-generation functions read-only on mirbi, reading the
  pinned original `logos.c` and theme header. Its zlib 1.3.1 output exactly
  matched the local zlib 1.4 output, including complete ICO bytes and SHA-256.
  This is an asset-tool reproducibility check, not application compilation.
- Rendered and visually inspected `review/upstream_icon_sheet.png` directly
  from the generated C++ alpha arrays. All icons have recognizable intended
  silhouettes; there were no blank masks, wrong offsets, or row inversions.
  This contact sheet is source-data inspection, not a Windows UI screenshot.
- Read the native UI changes and verified its use of the canonical
  `companion::assets::Icon` / `IconBitmapView` / `GetIcon` interface.
- Ran whitespace-diff inspection without errors.

## Independent UI findings

No new source-level blocker was found in the reviewed UI delta:

1. Navigation presents four root groups and Back plus 3, 3, 4, or 2 children.
   A constexpr assertion checks every service-facing page appears exactly once
   and every level has at most five controls, including Back. Folder navigation
   changes local view state and does not issue console commands.
2. The first twelve asset enum entries match the existing twelve leaf-page IDs;
   group and Back mappings are explicit. The source sidebar has twelve textual
   routes in three groups; this desktop grouping is documented as an adaptation.
3. Both D2D and GDI upload real alpha masks with premultiplied BGRA color. Both
   preserve aspect ratio. D2D bitmap DPI is explicit; native controls receive
   physical-pixel destination boxes. Cached D2D/HBITMAP resources are released
   when their target or palette changes. `msimg32` is present in the link list.
4. Dark colors come from the exact Obsidian header. The light palette is
   explicitly identified as a desktop adaptation. High-contrast colors retain
   priority over a device palette. The original square-panel radius is applied.
5. Native buttons now retain the push-button role and use custom drawing.
   `WM_NCCREATE` passes through `DefWindowProcW`, preserving standard window
   caption initialization. Action dispatch checks the originating HWND and that
   its control is visible and enabled. Focus/drawing events do not become USB
   actions merely because an ID is present.
6. A console palette is applied only with opt-in, a connected state, `Synced`,
   a nonempty snapshot, a matching nonzero session epoch, valid 24-bit colors,
   and neither offline mode nor Windows high contrast. The service layer still
   owns supported-interface provenance and stale-snapshot invalidation.
7. The subsequent offline-key delta was independently read against
   `/tmp/exoboot-ui-before-keygate.cpp`. Both key buttons are disabled in offline
   mode; Import exits before opening a file dialog and Clear exits before
   confirmation or dispatch. The RU/EN explanation matches this behavior.
   The reviewed UI fingerprint below includes this narrowly scoped correction.

There is no supported theme-query contract in the pinned production MEAPI/IPMI.
Current code must retain Unsupported rather than create a palette from HELLO,
the MA_INFO route number, a local default, or the gateway's fixed CSS. The UI
does not turn its local Obsidian choice into a synchronization claim. See
`docs/CONSOLE_THEME_CONTRACT.md` for the actual boundary.

## Follow-up ownership and limits

The executable's separate `resources/exoboot.ico` now uses the same original
brand geometry and source accent as the runtime HICON. Its deterministic
generation and `--check` coverage are part of this reviewed delta. The root also
removed the unused former purple SVG; no replacement or second logo was drawn.

The root must renew the complete R20 content digest before compiling this delta.
R21 compilation/linkage and R22 Windows rendering, UI Automation, DPI, keyboard,
and theme-state behavior are separate evidence. The contact sheet does not
establish those runtime results.

## Reviewed fingerprints

| File | SHA-256 |
| --- | --- |
| `src/ui.cpp` | `c1ecfed486bfb3702462a679bf9f51d3ff20bbdeb95c322f9703481bd8f2c06a` |
| `include/companion/ui_model.hpp` | `8bce9e91f62c1446c9a59358ceb1ed6221a12e97143f85d948d44036799fa7ee` |
| `include/companion/upstream_icons.hpp` | `69e21aaa203378b5358862f1d7e9d7e9e12dde399e88c56a5398a1410234dba7` |
| `include/companion/generated/upstream_icon_data.hpp` | `52c19ad321881e345d9f619af9fc98ee601311d4326d2cba77a9d65930a9bd3c` |
| `scripts/generate_upstream_icons.py` | `aa949e9971e4b9a061f5f300af7540eba89dae0636bc41e0e78b1c8e5e97e642` |
| `resources/exoboot.ico` | `f1266e581bb4b831a75866571aa8cebe106c2686c0e4460a14e6ffdeaae43700` |
| `resources/upstream/SOURCE_MANIFEST.json` | `6ce01c05aa043cc886fecacc2ef3217d1a7ce12b76c199236ca7f938f9565d39` |
| `resources/upstream/ICON_ATLAS_MANIFEST.json` | `889a6466bd0cccf886a28fac6a9d78c3a457fd291550fff5682b6941960045c9` |
