/* SPDX-License-Identifier: GPL-2.0-only */
#include "modal.h"
#include <exo_ui_theme.h>

static lv_style_t scrim, panel, buttons, normal, pressed, inactive;
static bool styles_ready;

static void init_styles(void)
{
    if (styles_ready) return;
    lv_style_copy(&scrim, &lv_style_plain_color);
    scrim.body.main_color = LV_COLOR_BLACK;
    scrim.body.grad_color = LV_COLOR_BLACK;
    scrim.body.opa = LV_OPA_60;
    scrim.body.border.width = 0;
    scrim.body.shadow.width = 0;
    scrim.body.radius = EXO_UI_CORNER_PANEL;
    lv_style_copy(&panel, lv_theme_get_current()->mbox.bg);
    panel.body.main_color = LV_COLOR_HEX(EXO_RAISED);
    panel.body.grad_color = panel.body.main_color;
    panel.body.opa = LV_OPA_COVER;
    panel.body.radius = EXO_UI_CORNER_PANEL;
    panel.body.border.width = EXO_UI_BORDER_WIDTH;
    panel.body.border.color = LV_COLOR_HEX(EXO_BORDER);
    panel.body.shadow.width = 0;
    panel.body.padding.hor = 24;
    panel.body.padding.ver = 24;
    panel.body.padding.inner = 20;
    panel.text.color = LV_COLOR_HEX(EXO_TEXT);
    panel.text.font = &interui_20;
    lv_style_copy(&buttons, &lv_style_transp);
    buttons.body.padding.hor = 0;
    buttons.body.padding.ver = 0;
    buttons.body.padding.inner = 12;
    lv_style_copy(&normal, lv_theme_get_current()->mbox.btn.rel);
    normal.body.main_color = LV_COLOR_HEX(EXO_SURFACE);
    normal.body.grad_color = normal.body.main_color;
    normal.body.opa = LV_OPA_COVER;
    normal.body.radius = EXO_UI_CORNER_PANEL;
    normal.body.border.width = 0;
    normal.body.shadow.width = 0;
    normal.body.padding.ver = 14;
    normal.text.color = LV_COLOR_HEX(EXO_TEXT);
    normal.text.font = &interui_20;
    lv_style_copy(&pressed, &normal);
    pressed.body.main_color = LV_COLOR_HEX(EXO_ACTIVE);
    pressed.body.grad_color = pressed.body.main_color;
    pressed.body.border.width = EXO_UI_BORDER_FOCUS;
    pressed.body.border.color = LV_COLOR_HEX(EXO_ACCENT);
    lv_style_copy(&inactive, &normal);
    inactive.body.main_color = LV_COLOR_HEX(EXO_DISABLED);
    inactive.body.grad_color = inactive.body.main_color;
    inactive.text.color = LV_COLOR_HEX(EXO_DISABLED_TEXT);
    styles_ready = true;
}

lv_obj_t *exo_modal_create(lv_coord_t width)
{
    init_styles();
    lv_obj_t *bg = lv_obj_create(lv_scr_act(), NULL);
    lv_obj_set_style(bg, &scrim);
    lv_obj_set_size(bg, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_pos(bg, 0, 0);
    /* The scrim consumes outside clicks, but never executes an action. */
    lv_obj_set_click(bg, true);
    lv_obj_t *mbox = lv_mbox_create(bg, NULL);
    lv_mbox_set_style(mbox, LV_MBOX_STYLE_BG, &panel);
    lv_obj_set_width(mbox, width);
    lv_mbox_set_recolor_text(mbox, true);
    return mbox;
}

void exo_modal_present(lv_obj_t *mbox)
{
    lv_mbox_set_style(mbox, LV_MBOX_STYLE_BTN_BG, &buttons);
    lv_mbox_set_style(mbox, LV_MBOX_STYLE_BTN_REL, &normal);
    lv_mbox_set_style(mbox, LV_MBOX_STYLE_BTN_PR, &pressed);
    lv_mbox_set_style(mbox, LV_MBOX_STYLE_BTN_INA, &inactive);
    lv_mbox_set_style(mbox, LV_MBOX_STYLE_BTN_TGL_REL, &normal);
    lv_mbox_set_style(mbox, LV_MBOX_STYLE_BTN_TGL_PR, &pressed);
    lv_obj_align(mbox, NULL, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_top(mbox, true);
}
