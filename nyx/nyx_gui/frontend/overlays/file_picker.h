/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_FILE_PICKER_H
#define EXO_FILE_PICKER_H
#include <exo_ui_theme.h>
#include "../theme/flat_rows.h"

/* Native list preserves exact filenames, scrolling and original callbacks. */
static inline void exo_file_picker_style(lv_obj_t *list)
{
    static lv_style_t background, normal, active, disabled;
    static bool ready;
    if (!ready)
    {
        lv_style_copy(&background, lv_list_get_style(list, LV_LIST_STYLE_BG));
        background.body.opa = LV_OPA_TRANSP;
        background.body.border.width = 0;
        background.body.shadow.width = 0;
        exo_flat_row_styles(&normal, &active,
                            lv_list_get_style(list, LV_LIST_STYLE_BTN_REL));
        normal.body.padding.ver = 12;
        active.body.padding.ver = 12;
        lv_style_copy(&disabled, &normal);
        disabled.text.color = LV_COLOR_HEX(EXO_DISABLED_TEXT);
        ready = true;
    }
    lv_list_set_style(list, LV_LIST_STYLE_BG, &background);
    lv_list_set_style(list, LV_LIST_STYLE_BTN_REL, &normal);
    lv_list_set_style(list, LV_LIST_STYLE_BTN_PR, &active);
    lv_list_set_style(list, LV_LIST_STYLE_BTN_TGL_REL, &active);
    lv_list_set_style(list, LV_LIST_STYLE_BTN_TGL_PR, &active);
    lv_list_set_style(list, LV_LIST_STYLE_BTN_INA, &disabled);
}
#endif
