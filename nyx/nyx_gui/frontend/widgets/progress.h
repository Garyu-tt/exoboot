/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WIDGET_PROGRESS_H
#define EXO_WIDGET_PROGRESS_H
#include <exo_ui_theme.h>

/* Styling only. Native LVGL range/value and backend progress ownership remain. */
static inline void exo_progress_palette(lv_style_t *style, const lv_style_t *base, unsigned rgb)
{
    lv_style_copy(style, base);
    style->body.main_color = LV_COLOR_HEX(rgb);
    style->body.grad_color = style->body.main_color;
    style->body.radius = EXO_UI_CORNER_PANEL;
    style->body.border.width = 0;
    style->body.shadow.width = 0;
    style->body.opa = LV_OPA_COVER;
    style->body.padding.hor = 0;
    style->body.padding.ver = 0;
}
static inline lv_style_t *exo_progress_track(void)
{
    static lv_style_t track;
    static bool ready;
    if (!ready)
    {
        exo_progress_palette(&track, lv_theme_get_current()->bar.bg, EXO_BORDER);
        ready = true;
    }
    return &track;
}
static inline void exo_progress_style(lv_obj_t *bar)
{
    static lv_style_t fill;
    static bool ready;
    if (!ready)
    {
        exo_progress_palette(&fill, lv_theme_get_current()->bar.indic, EXO_ACCENT_MID);
        ready = true;
    }
    lv_bar_set_style(bar, LV_BAR_STYLE_BG, exo_progress_track());
    lv_bar_set_style(bar, LV_BAR_STYLE_INDIC, &fill);
    lv_obj_set_click(bar, false);
}
#endif
