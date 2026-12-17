/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WIDGET_SELECT_H
#define EXO_WIDGET_SELECT_H
#include <exo_ui_theme.h>
#include "../theme/shared_palette.h"

/* Closed selector is flat; the expanded list must be opaque to cover rows. */
static inline void exo_select_style(lv_obj_t *obj)
{
    static lv_style_t closed, opened, selected;
    lv_style_copy(&closed, lv_ddlist_get_style(obj, LV_DDLIST_STYLE_BG));
    closed.body.main_color = LV_COLOR_HEX(EXO_BASE);
    closed.body.grad_color = closed.body.main_color;
    closed.body.border.width = 0;
    closed.body.shadow.width = 0;
    closed.body.opa = LV_OPA_TRANSP;
    closed.text.color = LV_COLOR_HEX(EXO_ACCENT);
    closed.body.padding.hor = 8;
    closed.body.padding.ver = 6;
    lv_style_copy(&opened, &closed);
    opened.body.main_color = LV_COLOR_HEX(EXO_RAISED);
    opened.body.grad_color = opened.body.main_color;
    opened.body.opa = LV_OPA_COVER;
    opened.text.color = LV_COLOR_HEX(EXO_TEXT);
    lv_style_copy(&selected, &opened);
    selected.body.main_color = LV_COLOR_HEX(EXO_ACTIVE);
    selected.body.grad_color = selected.body.main_color;
    selected.text.color = LV_COLOR_HEX(EXO_ACCENT);
    exo_interface_style_bind(&closed, EXUI_THEME_BASE, EXUI_THEME_ACCENT, EXUI_THEME_FIELD_COUNT);
    exo_interface_style_bind(&opened, EXUI_THEME_RAISED, EXUI_THEME_TEXT, EXUI_THEME_FIELD_COUNT);
    exo_interface_style_bind(&selected, EXUI_THEME_ACTIVE, EXUI_THEME_ACCENT, EXUI_THEME_FIELD_COUNT);
    lv_ddlist_set_style(obj, LV_DDLIST_STYLE_BG, &closed);
    lv_ddlist_set_style(obj, LV_DDLIST_STYLE_PR, &closed);
    lv_ddlist_set_style(obj, LV_DDLIST_STYLE_BGO, &opened);
    lv_ddlist_set_style(obj, LV_DDLIST_STYLE_SEL, &selected);
}

/* A value label is not an independent input target. */
static inline lv_obj_t *exo_select_value_create(lv_obj_t *row)
{
    static lv_style_t value_style;
    lv_style_copy(&value_style, &lv_style_plain);
    value_style.text.font = &interui_20;
    value_style.text.color = LV_COLOR_HEX(EXO_ACCENT);
    exo_interface_style_bind(&value_style, EXUI_THEME_FIELD_COUNT, EXUI_THEME_ACCENT, EXUI_THEME_FIELD_COUNT);
    lv_obj_t *value = lv_label_create(row, NULL);
    lv_obj_set_style(value, &value_style);
    lv_label_set_long_mode(value, LV_LABEL_LONG_CROP);
    lv_obj_set_size(value, 175, 24);
    lv_label_set_align(value, LV_LABEL_ALIGN_RIGHT);
    lv_obj_set_click(value, false);
    return value;
}
static inline void exo_select_value_render(lv_obj_t *value, const char *text)
{
    lv_label_set_text(value, text);
    lv_obj_align(value, NULL, LV_ALIGN_IN_RIGHT_MID, -14, 0);
}
#endif
