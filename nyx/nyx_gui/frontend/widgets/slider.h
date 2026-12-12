/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WIDGET_SLIDER_H
#define EXO_WIDGET_SLIDER_H
#include <exo_ui_theme.h>

/* Keep native range, pointer handling and callback; use a slim visual track. */
static inline void exo_slider_style(lv_obj_t *obj)
{
    static lv_style_t track, fill, knob;
    lv_style_copy(&track, lv_slider_get_style(obj, LV_SLIDER_STYLE_BG));
    track.body.main_color = LV_COLOR_HEX(EXO_BORDER);
    track.body.grad_color = track.body.main_color;
    track.body.radius = LV_RADIUS_CIRCLE;
    track.body.border.width = 0;
    track.body.shadow.width = 0;
    track.body.opa = LV_OPA_COVER;
    track.body.padding.hor = 0;
    track.body.padding.ver = 10;
    lv_style_copy(&fill, &track);
    fill.body.main_color = LV_COLOR_HEX(EXO_ACCENT_MID);
    fill.body.grad_color = fill.body.main_color;
    fill.body.padding.ver = 0;
    lv_style_copy(&knob, &fill);
    knob.body.main_color = LV_COLOR_HEX(EXO_TEXT);
    knob.body.grad_color = knob.body.main_color;
    lv_obj_set_height(obj, 28);
    lv_slider_set_knob_in(obj, true);
    lv_slider_set_style(obj, LV_SLIDER_STYLE_BG, &track);
    lv_slider_set_style(obj, LV_SLIDER_STYLE_INDIC, &fill);
    lv_slider_set_style(obj, LV_SLIDER_STYLE_KNOB, &knob);
}
#endif
