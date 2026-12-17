/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WIDGET_TABS_H
#define EXO_WIDGET_TABS_H
#include <exo_ui_theme.h>
#include "../theme/shared_palette.h"
#define EXO_SETUP_TAB_X 24
#define EXO_SETUP_TAB_Y 88
#define EXO_SETUP_TAB_W 184
#define EXO_SETUP_TAB_STEP 192
#define EXO_SETUP_TAB_H 52

/* Native button remains the focus/input target; underline is decoration. */
static inline void exo_tab_position(lv_obj_t *button, unsigned index, bool active)
{
    lv_obj_set_size(button, EXO_SETUP_TAB_W, EXO_SETUP_TAB_H);
    lv_obj_set_pos(button, EXO_SETUP_TAB_X + index * EXO_SETUP_TAB_STEP, EXO_SETUP_TAB_Y);
    if (active)
    {
        static lv_style_t underline_style;
        lv_style_copy(&underline_style, &lv_style_plain_color);
        underline_style.body.main_color = LV_COLOR_HEX(EXO_ACCENT);
        underline_style.body.grad_color = underline_style.body.main_color;
        underline_style.body.border.width = 0;
        underline_style.body.shadow.width = 0;
        exo_interface_style_bind(&underline_style, EXUI_THEME_ACCENT, EXUI_THEME_FIELD_COUNT, EXUI_THEME_FIELD_COUNT);
        lv_obj_t *line = lv_obj_create(button, NULL);
        lv_obj_set_style(line, &underline_style);
        lv_obj_set_size(line, EXO_SETUP_TAB_W - 16, 3);
        lv_obj_set_pos(line, 8, EXO_SETUP_TAB_H - 5);
        lv_obj_set_click(line, false);
    }
}
#endif
