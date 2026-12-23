/*
 * Copyright (c) 2018-2026 CTCaer
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms and conditions of the GNU General Public License,
 * version 2, as published by the Free Software Foundation.
 *
 * This program is distributed in the hope it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef _GUI_H_
#define _GUI_H_

#include <libs/lvgl/lvgl.h>

typedef struct _emmc_tool_gui_t
{
	lv_obj_t *label_log;
	lv_obj_t *label_info;
	lv_obj_t *label_pct;
	lv_obj_t *label_finish;
	lv_obj_t *bar;
	lv_style_t *bar_teal_bg;
	lv_style_t *bar_teal_ind;
	lv_style_t *bar_white_bg;
	lv_style_t *bar_white_ind;
	lv_style_t *bar_orange_bg;
	lv_style_t *bar_orange_ind;
	char *txt_buf;
	char *base_path;
	bool raw_emummc;
} emmc_tool_gui_t;

typedef struct _gui_status_bar_ctx
{
	lv_obj_t *bar_bg;
	lv_obj_t *mid;
	lv_obj_t *time_temp;
	lv_obj_t *temp_symbol;
	lv_obj_t *temp_degrees;
	lv_obj_t *battery;
	lv_obj_t *battery_more;
} gui_status_bar_ctx;

extern lv_style_t hint_small_style;
extern lv_style_t hint_small_style_white;
extern lv_style_t monospace_text;

extern lv_obj_t *payload_list;
extern lv_obj_t *autorcm_btn;
extern lv_obj_t *close_btn;

extern lv_img_dsc_t *icon_switch;
extern lv_img_dsc_t *icon_payload;
extern lv_img_dsc_t *icon_lakka;

extern lv_img_dsc_t *hekate_bg;

extern lv_style_t btn_transp_rel, btn_transp_pr, btn_transp_tgl_rel, btn_transp_tgl_pr, btn_transp_ina;
extern lv_style_t ddlist_transp_bg, ddlist_transp_sel;
extern lv_style_t tabview_btn_pr, tabview_btn_tgl_pr;

extern lv_style_t mbox_darken;

extern char *text_color;

extern gui_status_bar_ctx status_bar;

void reload_nyx(lv_obj_t *obj, bool force);
lv_img_dsc_t *bmp_to_lvimg_obj(const char *path);
bool nyx_emmc_check_battery_enough();
lv_res_t nyx_mbox_action(lv_obj_t * btns, const char * txt);
lv_res_t nyx_win_close_action(lv_obj_t * btn);
void nyx_window_toggle_buttons(lv_obj_t *win, bool disable);
lv_obj_t *nyx_create_standard_window(const char *win_title, lv_action_t close_action);
lv_obj_t *exo_create_detail_window(const char *title, lv_action_t close_action);
void exo_detail_enable_scroll(lv_obj_t *win);
void exo_detail_restore_viewport(lv_obj_t *win);
lv_obj_t *exo_operation_begin(const char *title, lv_action_t close_action, emmc_tool_gui_t *gui);
void exo_operation_end(lv_obj_t *win, emmc_tool_gui_t *gui);
void nyx_create_onoff_button(lv_theme_t *th, lv_obj_t *parent, lv_obj_t *btn, const char *btn_name, lv_action_t action, bool transparent);
lv_res_t nyx_generic_onoff_toggle(lv_obj_t *btn);
void manual_system_maintenance(bool refresh);
void nyx_load_and_run();
void exo_ipmi_load_startup(void);
void exo_open_autoboot_picker(void (*select)(unsigned, bool));
lv_obj_t *exo_ui_window_row(lv_obj_t *parent, unsigned row, const char *label,
                            const char *help, lv_action_t action);
/* Explicit action effects, not access controls. A selector can lead to
 * writes even when opening the selector itself is read-only. */
#define EXO_HELP_READ        "#82D9B2 READ# "
#define EXO_HELP_EXPORT      "#65CFFF EXPORT# "
#define EXO_HELP_WRITE       "#FFBF69 WRITE# "
#define EXO_HELP_OVERWRITE   "#FF887A OVERWRITE# "
#define EXO_HELP_CONFIG      "#FFBF69 CONFIG# "
#define EXO_HELP_BOOT        "#65CFFF BOOT# "
#define EXO_HELP_EXTERNAL    "#FFBF69 EXTERNAL# "
#define EXO_HELP_SESSION     "#65CFFF SESSION# "
#define EXO_HELP_POLICY      "#FFBF69 POLICY# "
#define EXO_HELP_MENU        "#9DAFC3 MENU# "
#define EXO_HELP_UNAVAILABLE "#A0A0A0 UNAVAILABLE# "
#define EXO_HELP_POWER       "#FFBF69 POWER# "

void exo_ui_page(lv_obj_t *parent, const char *title, const char *subtitle);
lv_obj_t *exo_ui_row(lv_obj_t *parent, int column, int row, const char *label,
                    const char *description, lv_action_t action);
lv_obj_t *exo_ui_compact_action(lv_obj_t *parent, int x, int y, int width,
                                int height, const char *label, lv_action_t action);

#endif
