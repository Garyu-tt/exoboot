#ifndef EXO_FLAT_ROWS_H
#define EXO_FLAT_ROWS_H
#include <exo_ui_theme.h>

/* Visual style only: preserve the native LVGL object and action contracts. */
static inline void exo_flat_row_styles(lv_style_t *normal, lv_style_t *active,
                                      const lv_style_t *base)
{
    lv_style_copy(normal, base);
    normal->body.main_color = LV_COLOR_HEX(EXO_SURFACE);
    normal->body.grad_color = normal->body.main_color;
    normal->body.radius = EXO_UI_CORNER_ROW;
    normal->body.border.width = EXO_UI_BORDER_WIDTH;
    normal->body.border.part = LV_BORDER_FULL;
    normal->body.border.color = LV_COLOR_HEX(EXO_BORDER);
    normal->body.border.opa = LV_OPA_COVER;
    normal->body.empty = 0;
    normal->body.shadow.width = 0;
    normal->body.opa = LV_OPA_COVER;
    normal->text.color = LV_COLOR_HEX(EXO_TEXT);
    lv_style_copy(active, normal);
    active->body.main_color = LV_COLOR_HEX(EXO_ACTIVE);
    active->body.grad_color = active->body.main_color;
    active->body.opa = LV_OPA_COVER;
    active->body.border.width = EXO_UI_BORDER_FOCUS;
    active->body.border.color = LV_COLOR_HEX(EXO_ACCENT);
}
#endif
