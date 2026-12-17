/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXUI_CATALOG_H
#define EXUI_CATALOG_H
#include "core.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Stable presentation binding, separate from legacy Nyx and MEAPI numbers. */
enum { EXUI_VIEW_FOLDER, EXUI_VIEW_DASHBOARD, EXUI_VIEW_CONNECTIONS,
    EXUI_VIEW_MEAPI, EXUI_VIEW_IPMI, EXUI_VIEW_UPDATES, EXUI_VIEW_PAIRING,
    EXUI_VIEW_BOOT, EXUI_VIEW_FILES, EXUI_VIEW_DIAGNOSTICS, EXUI_VIEW_MODULES,
    EXUI_VIEW_NOTIFICATIONS, EXUI_VIEW_SETTINGS, EXUI_VIEW_GENERIC, EXUI_VIEW_THEME,
    EXUI_VIEW_ZEPHYR };
enum { EXUI_CAP_MEAPI=1u, EXUI_CAP_THEME=2u, EXUI_CAP_ZEPHYR=4u,
    EXUI_CAP_AUDIO=8u, EXUI_CAP_MODULES=16u, EXUI_CAP_ASMODEUS=32u };
/* Icon IDs 0..16 are the original current frontend menu_icons route IDs.
 * The two-chevron logo is resource identity 'exoboot.brand', not a new glyph. */
extern const exui_module exui_platform_catalog;
exui_result exui_register_platform(exui_registry *);
#ifdef __cplusplus
}
#endif
#endif
