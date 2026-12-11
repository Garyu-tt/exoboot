/* SPDX-License-Identifier: GPL-2.0-only */
#include <bdk.h>
#include "../gui.h"
#include "progress.h"

/* Keep the native backend in charge of progress, result text and I/O.
 * Active work retains the old full-screen input isolation. Only after
 * the synchronous operation returns is the review view made compact. */
lv_obj_t *exo_operation_begin(const char *title, lv_action_t close_action,
                              emmc_tool_gui_t *gui)
{
    lv_obj_t *win = exo_create_detail_window(title, close_action);
    lv_obj_set_size(win, LV_HOR_RES, LV_VER_RES);
    lv_obj_set_pos(win, 0, 0);
    nyx_window_toggle_buttons(win, true);

    lv_obj_t *content = lv_win_get_content(win);
    lv_win_set_layout(win, LV_LAYOUT_OFF);
    lv_page_set_scrl_fit(content, false, false);
    lv_page_set_scrl_height(content, 580);

    lv_obj_t *heading = lv_label_create(content, NULL);
    lv_obj_set_style(heading, &hint_small_style_white);
    lv_label_set_static_text(heading, "Operation status");
    lv_obj_set_pos(heading, 20, 12);

    lv_obj_t *bar = lv_bar_create(content, NULL);
    exo_progress_style(bar);
    lv_obj_set_size(bar, 720, 16);
    lv_bar_set_range(bar, 0, 100);
    lv_bar_set_value(bar, 0);
    lv_obj_set_pos(bar, 20, 46);
    lv_obj_set_opa_scale_enable(bar, true);
    lv_obj_set_opa_scale(bar, LV_OPA_0);
    gui->bar = bar;

    lv_obj_t *pct = lv_label_create(content, NULL);
    lv_label_set_recolor(pct, true);
    lv_obj_set_style(pct, lv_theme_get_current()->label.prim);
    lv_label_set_static_text(pct, "0%");
    lv_obj_set_pos(pct, 760, 38);
    lv_obj_set_opa_scale_enable(pct, true);
    lv_obj_set_opa_scale(pct, LV_OPA_0);
    gui->label_pct = pct;

    lv_obj_t *info_title = lv_label_create(content, NULL);
    lv_obj_set_style(info_title, &hint_small_style_white);
    lv_label_set_static_text(info_title, "Current task");
    lv_obj_set_pos(info_title, 20, 86);
    lv_obj_t *log_title = lv_label_create(content, NULL);
    lv_obj_set_style(log_title, &hint_small_style_white);
    lv_label_set_static_text(log_title, "Activity log");
    lv_obj_set_pos(log_title, 500, 86);

    gui->label_info = lv_label_create(content, NULL);
    lv_label_set_recolor(gui->label_info, true);
    lv_obj_set_style(gui->label_info, lv_theme_get_current()->label.prim);
    lv_label_set_long_mode(gui->label_info, LV_LABEL_LONG_BREAK);
    lv_obj_set_width(gui->label_info, 460);
    lv_obj_set_pos(gui->label_info, 20, 120);
    lv_label_set_static_text(gui->label_info, "Preparing...");

    gui->label_log = lv_label_create(content, NULL);
    lv_label_set_recolor(gui->label_log, true);
    lv_obj_set_style(gui->label_log, &monospace_text);
    lv_label_set_long_mode(gui->label_log, LV_LABEL_LONG_BREAK);
    lv_obj_set_width(gui->label_log, 460);
    lv_obj_set_pos(gui->label_log, 500, 120);
    lv_label_set_static_text(gui->label_log, "");

    gui->label_finish = lv_label_create(content, NULL);
    lv_label_set_recolor(gui->label_finish, true);
    lv_obj_set_style(gui->label_finish, lv_theme_get_current()->label.prim);
    lv_label_set_long_mode(gui->label_finish, LV_LABEL_LONG_BREAK);
    lv_obj_set_width(gui->label_finish, 460);
    lv_obj_set_pos(gui->label_finish, 20, 520);
    lv_label_set_static_text(gui->label_finish, "");
    return win;
}

void exo_operation_end(lv_obj_t *win, emmc_tool_gui_t *gui)
{
    /* Do not infer success from a returned void backend or progress=100.
     * Preserve its result, including errors and partial completion. */
    int info_bottom = 120 + lv_obj_get_height(gui->label_info);
    int log_bottom = 120 + lv_obj_get_height(gui->label_log);
    lv_obj_set_pos(gui->label_finish, 20, info_bottom + 16);
    int result_bottom = info_bottom + 16 + lv_obj_get_height(gui->label_finish);
    lv_page_set_scrl_height(lv_win_get_content(win),
                            MAX(540, MAX(log_bottom, result_bottom) + 24));
    exo_detail_restore_viewport(win);
    exo_detail_enable_scroll(win);
    nyx_window_toggle_buttons(win, false);
}
