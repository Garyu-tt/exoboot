# Third-party notices

[Credits](CREDITS.md) · [Source notice inventory](NOTICE_INVENTORY.tsv) · [Root license](../../LICENSE)

Exoboot inherits Hekate/Nyx and preserves the repository's GPL-2.0 license.
Many project files specify `GPL-2.0-only`; other components carry their own
notices. The exact license and copyright text in each source file is retained.
This index is a navigation aid, not a relicensing of those components.

## Components present in the inspected default branch

| Component / material | Recorded authors or holders | License / authoritative notice |
| --- | --- | --- |
| Hekate bootloader and Nyx GUI | naehrwert, st4rk, CTCaer and file-level contributors | [Root LICENSE](../../LICENSE), [bootloader/main.c](../../bootloader/main.c), [Nyx About](../../nyx/nyx_gui/frontend/gui.c), [preserved credits](../upstream/HEKATE_REFERENCE.md) |
| Littlev Graphics Library | Gábor Kiss-Vámosi; existing adaptations retain their notices | MIT text in [`bdk/libs/lvgl/licence.txt`](../../bdk/libs/lvgl/licence.txt) |
| FatFs R0.13c | ChaN, with naehrwert/CTCaer modifications | Original permissive notice and modification headers in [`ff.c`](../../bdk/libs/fatfs/ff.c), [`ff.h`](../../bdk/libs/fatfs/ff.h), [`ffunicode.c`](../../bdk/libs/fatfs/ffunicode.c) |
| bcl / LZ77 | Marcus Geelnard | zlib-style notice in [`bdk/libs/compr/lz.c`](../../bdk/libs/compr/lz.c) and [`lz.h`](../../bdk/libs/compr/lz.h) |
| LZ4 | Yann Collet | BSD 2-Clause notice in [`lz4.c`](../../bdk/libs/compr/lz4.c) and [`lz4.h`](../../bdk/libs/compr/lz4.h) |
| BLZ decompression | rajkosto, SciresM | GPL notice and hactool derivation reference in [`blz.c`](../../bdk/libs/compr/blz.c), with [`blz.h`](../../bdk/libs/compr/blz.h) |
| elfload | Owen Shepherd, M4xw | Permissive notice in [`elfload.h`](../../bdk/ianos/elfload/elfload.h) and companion sources |
| ELF definitions | Erik Theisen | Original notice in [`elf.h`](../../bdk/ianos/elfload/elf.h) |
| Minerva Training Cell | CTCaer | [Component README](../../modules/hekate_libsys_minerva/README.md), source headers and [upstream project](https://github.com/CTCaer/minerva_tc) |
| Tegra DRAM / LP0 / UPHY-derived material | NVIDIA Corporation, Google Inc., CTCaer and other named file authors | [`sdram_param_t210.h`](../../bdk/mem/sdram_param_t210.h), [`sys_sdramlp0.c`](../../modules/hekate_libsys_lp0/sys_sdramlp0.c), [`meapi_uphy_b01.c`](../../bdk/net/meapi_uphy_b01.c) |
| Atmosphère integration / patch material | Atmosphère-NX, CTCaer and other named file authors | [`secmon_exo.c`](../../bootloader/hos/secmon_exo.c), [`pkg2_patches.inl`](../../bootloader/hos/pkg2_patches.inl) |
| Broadcom FullMAC reference material | Broadcom Corporation | ISC source attribution preserved in [`meapi_fullmac.c`](../../bdk/net/meapi_fullmac.c) |
| USB mass-storage-derived material | Alan Stern, Samsung Electronics and other named file authors | [`usb_gadget_ums.c`](../../bdk/usb/usb_gadget_ums.c) |
| Fuel-gauge-derived material | Samsung Electronics and other named file authors | [`max17050.c`](../../bdk/power/max17050.c), [`max17050.h`](../../bdk/power/max17050.h) |
| SD/MMC definitions | Pierre Ossman; Hewlett-Packard Company and other named file authors | [`sd_def.h`](../../bdk/storage/sd_def.h), [`mmc_def.h`](../../bdk/storage/mmc_def.h) |
| Utility routine | The Regents of the University of California | Embedded notice in [`bdk/utils/util.c`](../../bdk/utils/util.c) |
| Embedded font/symbol source | CTCaer notices in existing generated font files | [`bdk/libs/lvgl/lv_fonts/`](../../bdk/libs/lvgl/lv_fonts/); existing source headers are retained |
| Other Hekate/BDK contributions | balika011, Ced2911, langerhans, M4xw, naehrwert, Rajko Stojadinovic / rajkosto, Reisyukaku, SciresM, shchmue, shuffle2, st4rk and CTCaer | Exact source-to-notice mapping in [NOTICE_INVENTORY.tsv](NOTICE_INVENTORY.tsv) |

The inventory also retains repeated, per-file notices. It is intentionally not
reduced to the short list above. The original source files and their complete
permission/disclaimer text remain part of the repository.

## UI and Companion integration branches

These components are recorded in open UI/Companion work, not silently imported
into the default firmware by this documentation change. Immutable links point to
the inspected source revisions.

| Component | Attribution and notice |
| --- | --- |
| Original Exoboot two-chevron geometry | Project `bdk/exo_brand_mark.h`; retained GPL-2.0-only geometry. [R01 artwork notice](https://github.com/Garyu-tt/exoboot/blob/b0737db613d491d8c71fb6db922cc891b322c5c5/design/exoboot-vector-r01/LICENSES.md). |
| Zephyr wind artwork | Lucide v0.456.0, Lucide Contributors; Feather portions credit Cole Bemis. ISC notice and retained attribution in the same [R01 artwork notice](https://github.com/Garyu-tt/exoboot/blob/b0737db613d491d8c71fb6db922cc891b322c5c5/design/exoboot-vector-r01/LICENSES.md). |
| zlib 1.3.1 `contrib/puff` | Mark Adler; copyright and permissive notice in `puff.h`. [Companion notices](https://github.com/Garyu-tt/exoboot/blob/aaa0acc8e060c3acb1d8448ba2ee458674650e17/tools/exoboot/companion/third_party/NOTICES.md). |
| Microsoft.Web.WebView2 1.0.3179.45 | Microsoft; original package license retained with the loader. Evergreen WebView2 Runtime is an external prerequisite. [Companion notices](https://github.com/Garyu-tt/exoboot/blob/aaa0acc8e060c3acb1d8448ba2ee458674650e17/tools/exoboot/companion/third_party/NOTICES.md). |
| LLVM-MinGW, MinGW runtime, Winpthreads | Original toolchain/runtime notices retained in the [license directory](https://github.com/Garyu-tt/exoboot/tree/aaa0acc8e060c3acb1d8448ba2ee458674650e17/tools/exoboot/companion/third_party/licenses). |
| Connect and shared UI assets | [Connect source/artwork notice](https://github.com/Garyu-tt/exoboot/blob/b0737db613d491d8c71fb6db922cc891b322c5c5/tools/exoboot/connect/LICENSES.md) and [R03 license/provenance collection](https://github.com/Garyu-tt/exoboot/tree/b0737db613d491d8c71fb6db922cc891b322c5c5/design/exoboot-ui-r03/licenses). |

This PR includes only selected documented screenshots and presentation assets,
not the Companion executable, Microsoft runtime or server toolchain. Their
appearance in a screenshot is not a new binary redistribution.

## External experimental environments

The linked P0/P1 experiments use Linux/Ubuntu/Alpine guest artifacts, ARM64
Switchroot/L4T and Tegra software, Mesa/VirGL and other pinned native dependencies.
Those projects retain their own copyright and licensing. A report, source link
or screenshot does not relicense an operating-system image or proprietary driver.
Exact inputs and notices belong with the experiment's source/build manifest;
see [P1 evidence](https://github.com/Garyu-tt/exoboot/pull/287) and
[continuation](https://github.com/Garyu-tt/exoboot/pull/290).

Skrillex is a separate repository. Its license and integration boundaries remain
those of its own source and the selected integration; this document makes no
new compatibility determination about combining differently licensed binaries.

## Presentation assets

The full retained Lucide/Feather ISC notice and the original Exoboot geometry
notice are included locally in [public-media/upstream/LICENSES.md](../../design/public-media/upstream/LICENSES.md),
alongside the reused R02 vector reference.


**Work Sans**: Copyright 2019 The Work Sans Project Authors
(https://github.com/weiweihuanghuang/Work-Sans). SIL Open Font License 1.1.
The bundled Regular/Bold font inputs and original license are retained under
[`design/public-identity/fonts/`](../../design/public-identity/fonts/), with
[`FONT-LICENSE.txt`](../../design/public-identity/FONT-LICENSE.txt). SVG lettering
is exported as outlines; original font licensing remains attached to the sources.


All new editable vector artwork is kept under [`docs/assets/`](../assets/).
The Exoboot mark retains the established geometry and its source attribution.
The artwork manifest, generator and [media provenance](MEDIA_PROVENANCE.md)
distinguish original composition, reused project artwork, actual application
captures, fixture data and the physical S27 framebuffer.

No existing license, source copyright header or upstream acknowledgement is
removed. The previous README's complete upstream reference and credits remain
available in [`HEKATE_REFERENCE.md`](../upstream/HEKATE_REFERENCE.md).

## Shared presentation artwork

The original Exoboot geometry and Work Sans notices are recorded in
[ASSET_NOTICES.md](../../design/public-identity/ASSET_NOTICES.md). Reused geometry
retains its original GPL-2.0-only provenance; the new Skrillex mark is a distinct
drawing. This presentation does not relicense runtime code.
