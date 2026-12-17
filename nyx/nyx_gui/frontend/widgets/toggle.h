/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WIDGET_TOGGLE_H
#define EXO_WIDGET_TOGGLE_H
#include <exo_ui_theme.h>
#include "../theme/shared_palette.h"

/* The row is the sole input owner for touch, Joy-Con and remote pointer.
 * The indicator uses only LVGL objects enabled in the Nyx configuration. */
static lv_style_t exo_toggle_off, exo_toggle_on, exo_toggle_knob;

static inline lv_obj_t *exo_toggle_create(lv_obj_t *row)
{
    lv_style_copy(&exo_toggle_off, &lv_style_plain_color);
    exo_toggle_off.body.main_color = LV_COLOR_HEX(EXO_BORDER);
    exo_toggle_off.body.grad_color = exo_toggle_off.body.main_color;
    exo_toggle_off.body.radius = LV_RADIUS_CIRCLE;
    exo_toggle_off.body.border.width = 0;
    exo_toggle_off.body.shadow.width = 0;
    exo_toggle_off.body.opa = LV_OPA_COVER;
    lv_style_copy(&exo_toggle_on, &exo_toggle_off);
    exo_toggle_on.body.main_color = LV_COLOR_HEX(EXO_ACCENT_MID);
    exo_toggle_on.body.grad_color = exo_toggle_on.body.main_color;
    lv_style_copy(&exo_toggle_knob, &exo_toggle_off);
    exo_toggle_knob.body.main_color = LV_COLOR_HEX(EXO_TEXT);
    exo_toggle_knob.body.grad_color = exo_toggle_knob.body.main_color;
    exo_interface_style_bind(&exo_toggle_off, EXUI_THEME_BORDER, EXUI_THEME_FIELD_COUNT, EXUI_THEME_FIELD_COUNT);
    exo_interface_style_bind(&exo_toggle_on, EXUI_THEME_ACCENT_MID, EXUI_THEME_FIELD_COUNT, EXUI_THEME_FIELD_COUNT);
    exo_interface_style_bind(&exo_toggle_knob, EXUI_THEME_TEXT, EXUI_THEME_FIELD_COUNT, EXUI_THEME_FIELD_COUNT);
    lv_obj_t *sw = lv_obj_create(row, NULL);
    lv_obj_set_style(sw, &exo_toggle_off);
    lv_obj_set_size(sw, 74, 34);
    lv_obj_align(sw, NULL, LV_ALIGN_IN_RIGHT_MID, -14, 0);
    lv_obj_set_click(sw, false);
    lv_obj_t *knob = lv_obj_create(sw, NULL);
    lv_obj_set_style(knob, &exo_toggle_knob);
    lv_obj_set_size(knob, 26, 26);
    lv_obj_set_pos(knob, 4, 4);
    lv_obj_set_click(knob, false);
    return sw;
}

static inline void exo_toggle_render(lv_obj_t *sw, bool enabled)
{
    lv_obj_set_style(sw, enabled ? &exo_toggle_on : &exo_toggle_off);
    lv_obj_set_pos(lv_obj_get_child(sw, NULL), enabled ? 44 : 4, 4);
}
#endif
