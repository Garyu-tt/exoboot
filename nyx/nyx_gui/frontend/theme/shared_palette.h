/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_FRONTEND_SHARED_PALETTE_H
#define EXO_FRONTEND_SHARED_PALETTE_H
#include <libs/lvgl/lvgl.h>
#include "../../../../exoboot/interface/theme.h"

/* Only static-lifetime styles may be registered. The existing renderer updates
 * their selected color roles in place after an owner revision, then invalidates
 * LVGL styles once. EXUI_THEME_FIELD_COUNT leaves that role unchanged. */
void exo_interface_style_bind(lv_style_t *style, unsigned background,
                              unsigned text, unsigned border);
#endif
