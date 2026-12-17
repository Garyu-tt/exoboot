# Exoboot visual source material

These are actual upstream assets and source files, retained with their original
bytes and license notices. They are not a newly drawn icon set. Every copied
file has a size and SHA-256 in `SOURCE_MANIFEST.json`.

## Primary source and license

- Repository: <https://github.com/Garyu-tt/exoboot>
- Pinned commit: `fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781`
- Original project license: [`LICENSE`](LICENSE), GNU GPL version 2.
- The symbol descriptors and definitions retain their original CTCaer copyright
  notices. `bdk/exo_ui_theme.h` explicitly declares `GPL-2.0-only`.
- No separate XABoot directory or identifier was found in the pinned tracked
  files. The user clarified that this name refers to Exoboot.

The full font pixels are not stored in the Exoboot git tree: its font descriptor
sources address data in `bootloader/sys/res.pak`. The matching external package
was obtained from the official Hekate **6.5.5 / Nyx 1.9.5** release, the same
versions declared by the pinned Exoboot `Versions.inc`:

<https://github.com/CTCaer/hekate/releases/download/v6.5.5/hekate_ctcaer_6.5.5_Nyx_1.9.5.zip>

The release archive SHA-256 is
`e3c6613fc9e099d00683063855812a6059247da6e9d75f2caa203f9e78e5df56`.
The extracted original `bootloader/sys/res.pak`, retained here as
`external/res.pak`, is 405,504 bytes with SHA-256
`3570aa7a28b6c7cc3bd1003f3e0aa6e3ef58064da9708717b18ab1e178f959bc`.
The root reviewer compared all three symbol descriptor files and
`lv_symbol_def.h` at Hekate tag `v6.5.5` to the pinned Exoboot versions and
confirmed byte-for-byte identity. External-release provenance is separate from
the copied git sources in `SOURCE_MANIFEST.json`; the resource pack is not
misrepresented as a file committed in Exoboot.

No firmware executable was installed or sent to a console. Only the resource
data needed for visual assets is used by the generator.

## Exact alpha extraction

`scripts/generate_upstream_icons.py` performs deterministic extraction without a
font replacement or manual redrawing:

- It verifies the recorded source-file and complete resource-pack hashes.
- `lv_conf.h` selects 8-bpp glyphs. The original 30-pixel font's 50 descriptors
  provide widths and offsets into the resource pack at base `0x14200`.
- `lv_symbol_def.h` supplies the actual index-to-symbol names. The older Unicode
  comments inside the font files are not used to substitute Font Awesome glyphs.
- The two original 192-by-192 BMPs are white shapes with an alpha byte. Their
  legacy BI_RGB headers can make general-purpose BMP viewers ignore alpha; the
  generator preserves that byte and converts bottom-up rows to top-down rows.
- The brand mask comes from the 200 literal one-pixel rectangles in the original
  `render_static_bootlogo` function. Cropping only the surrounding empty canvas
  gives a 133-by-100 double-chevron mask; its 6,800 opaque pixels are preserved.

The resulting C++ data contains 37 masks and 109,150 alpha bytes. It is included
through `include/companion/upstream_icons.hpp`; there is no Python, external
font engine, BMP decoder, or `res.pak` requirement at application runtime.

The API is `companion::assets::GetIcon(Icon)`, returning width, height, and a
top-down, tightly packed span of 8-bit coverage. Renderers supply the theme color
and must premultiply their BGRA upload where the target API requires it.

### Companion mapping

The first twenty masks are Companion's explicit selection of existing baseline
Exoboot resources. That older commit's sidebar is text-only, so this first table
is not claimed to be its original sidebar-icon assignment. The newer UI's
original navigation icons are appended separately, as described below.

| Companion icon | Original asset / symbol |
| --- | --- |
| Overview | `nyx/resources/icon_switch.bmp` |
| Connection | `SYMBOL_USB` |
| Meapi | `SYMBOL_FILE_CODE` |
| Ipmi | `SYMBOL_CAMERA` |
| Update | `SYMBOL_DOWNLOAD` |
| Key | `SYMBOL_KEY` |
| Boot | `nyx/resources/icon_payload.bmp` |
| Files | `SYMBOL_DIRECTORY` |
| Diagnostics | `SYMBOL_TEMPERATURE` |
| Modules | `SYMBOL_MODULES` |
| Notifications | `SYMBOL_HINT` |
| Settings | `SYMBOL_SETTINGS` |
| System | `SYMBOL_HOME` |
| Platform | `SYMBOL_CHIP` |
| Administration | `SYMBOL_TOOLS` |
| Companion | `SYMBOL_INFO` |
| Back | `SYMBOL_LEFT` |
| Brand | Original double-chevron rectangles in `bootloader/gfx/logos.c` |
| Charge | `SYMBOL_CHARGE` |
| StorageSd | `SYMBOL_SD` |

Charge and StorageSd are appended at enum indices 18 and 19. The first eighteen
indices and their masks are preserved. Dashboard charge and storage indicators
can therefore use the actual charging and SD-card symbols instead of the
connection or directory symbols. The firmware indicator uses existing Platform
(`SYMBOL_CHIP`). Adding these glyphs does not change the brand or executable ICO.

`ICON_ATLAS_MANIFEST.json` records each selected symbol index, resource offset,
dimensions, and resulting alpha SHA-256. It also records the generated header
digest and complete external resource provenance.

### Current five-root UI icons

`latest_ui/` contains unchanged `menu_icons.h`, `menu_icons.svg`, and
`root_routes.h` from Exoboot UI commit
`46b741f4f51efd6525c22e1aa53caa2538a34815`, pinned separately in
`LATEST_UI_MANIFEST.json`. This UI commit is a parent of the isolated combined
UI/Zephyr integration base `575b521debadb94074cf71643db8207a4ccdf3e0`.
Its five original roots are **Home, Boot, Device, Connections, Settings**.
The twelve original leaves retain IDs 0–11; the five roots retain IDs 12–16.

These seventeen original masks are 24×24 pixels, stored as 288 bytes of
high-nibble-first, 4-bit alpha. The generator expands each nibble by multiplying
it by 17; it does not render the SVG again or replace the artwork. Source SVG
and header preserve the complete **ISC/Lucide v0.468.0** notice, including the
attribution to Cole Bemis/Feather portions. The GPL project license is not
substituted for those notices.

`assets::MenuIcon(route_icon)` maps the exact shared-catalog route icon IDs to
the appended `Icon` values 20–36. Existing twenty values and alpha masks remain
unchanged. Out-of-range IDs resolve to an empty bitmap through `GetIcon`.

| Original route icon ID | Source key | Appended Icon |
| --- | --- | --- |
| 0 | about | MenuAbout |
| 1 | boot-manager | MenuBootManager |
| 2 | storage | MenuStorage |
| 3 | hardware | MenuHardware |
| 4 | setup | MenuSetup |
| 5 | virtual | MenuVirtual |
| 6 | usb | MenuUsb |
| 7 | remote | MenuRemote |
| 8 | maintenance | MenuMaintenance |
| 9 | diagnostics | MenuDiagnostics |
| 10 | security | MenuSecurity |
| 11 | power | MenuPower |
| 12 | home | MenuHome |
| 13 | boot | MenuBoot |
| 14 | device | MenuDevice |
| 15 | connections | MenuConnections |
| 16 | settings | MenuSettings |

The complete original enum, all seventeen keys, unique designated initializers,
exact source hashes, dimensions, and alpha lengths are validated before output.
The application icon still uses the original double chevron; appending these
navigation icons leaves its bytes and SHA-256 unchanged.

### Executable icon

The same generator creates `resources/exoboot.ico` from the original brand mask
and the verified `EXO_ACCENT` token (`65CFFF`). It contains transparent, 32-bit
RGBA PNG frames at 16, 24, 32, 48, 64, 128, and 256 pixels. Exact integer area
averaging preserves the original double-chevron proportions in a centered
seven-eighths-size box, matching the native runtime icon's fit. No new logo
geometry is drawn. PNG pixels use straight alpha; the native D2D/GDI renderers
separately premultiply their uploads as required.

The manifest records the complete ICO digest and the alpha and PNG digest for
every frame. The original unused hand-drawn SVG is no longer distributed.

### Reproduce or verify

Run from the source root on the Linux build server:

```sh
python3 scripts/generate_upstream_icons.py \
  --res-pak resources/upstream/external/res.pak \
  --res-pak-sha256 3570aa7a28b6c7cc3bd1003f3e0aa6e3ef58064da9708717b18ab1e178f959bc \
  --res-pak-origin https://github.com/CTCaer/hekate/releases/download/v6.5.5/hekate_ctcaer_6.5.5_Nyx_1.9.5.zip
```

Add `--check` to compare the checked-in generated header, executable ICO, and
provenance without writing. A missing pack, wrong digest, or changed descriptor causes a clear
failure. There is no placeholder atlas fallback. Review the source delta and
renew the R20 digest before compiling an application that includes new assets.

## Palette and navigation evidence

`bdk/exo_ui_theme.h` contains the real Obsidian RGB tokens: base `0A0E15`, chrome
`131A24`, surface `141D29`, border `293749`, active `153D50`, accent `65CFFF`, text
`E4EAF2`, muted `9DAFC3`, deep `090C12`, and raised `182330`. It defines the fixed
Obsidian identity and maps the legacy default saved background/hue pair. A host
light-mode adaptation must be identified as a Companion adaptation; this header
does not contain an upstream light/dark theme pair.

The **older baseline** `nyx/nyx_gui/frontend/registry/sidebar_routes.inc` contains:

- **SYSTEM:** Overview, Boot, Hardware, Storage.
- **PLATFORM:** Virtual Platform, Connectivity, Remote Management.
- **ADMINISTRATION:** System Setup, Maintenance, Diagnostics, Security, Power.

That baseline has twelve routes in three groups. The newer, independently pinned
UI source above supersedes this layout with the five original roots; the shared
interface registry uses that current source, without claiming it existed in the
older baseline. Additional client functions belong to nested routes.

Palette reuse is not console-theme synchronization. The existing unmodified
MEAPI and local HTTP gateway do not expose a theme identifier or palette query.
The independent fixed colors in `tools/exoboot/web/console.css` are not a device
theme response. See `docs/CONSOLE_THEME_CONTRACT.md` for the real local console
configuration fields and the explicit integration gap.
