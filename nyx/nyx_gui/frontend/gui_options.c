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

#include <stdlib.h>

#include <bdk.h>

#include "gui.h"
#include "overlays/modal.h"
#include "gui_info.h"
#include "widgets/toggle.h"
#include "widgets/select.h"
#include "widgets/slider.h"
#include "widgets/tabs.h"
#include "../config.h"
#include "../interface_owner.h"
#include "../../../exoboot/interface/setup_catalog.h"
#include <libs/lvgl/lv_themes/lv_theme_hekate.h>
#include <libs/lvgl/lvgl.h>

#define CLOCK_MIN_YEAR 2025
#define CLOCK_MAX_YEAR (CLOCK_MIN_YEAR + 10)
#define CLOCK_YEARLIST "2025\n2026\n2027\n2028\n2029\n2030\n2031\n2032\n2033\n2034\n2035"

static lv_obj_t *autoboot_btn;


static bool ini_changes_made = false;
static bool nyx_changes_made = false;

/* Only the settings owned by this page are snapshotted. Never copy
 * transient hardware state, pointers, or unrelated Nyx configuration. */
static struct {
	u32 autoboot, autoboot_list, bootwait, backlight, autohosoff, autonogc, updater2p;
} setup_saved;
static bool setup_saved_valid;

void nyx_options_clear_ini_changes_made()
{
	setup_saved.autoboot = h_cfg.autoboot;
	setup_saved.autoboot_list = h_cfg.autoboot_list;
	setup_saved.bootwait = h_cfg.bootwait;
	setup_saved.backlight = h_cfg.backlight;
	setup_saved.autohosoff = h_cfg.autohosoff;
	setup_saved.autonogc = h_cfg.autonogc;
	setup_saved.updater2p = h_cfg.updater2p;
	setup_saved_valid = true;
	ini_changes_made = false;
}

bool nyx_options_get_ini_changes_made()
{
	if (!setup_saved_valid)
		return ini_changes_made;
	return setup_saved.autoboot != h_cfg.autoboot ||
		setup_saved.autoboot_list != h_cfg.autoboot_list ||
		setup_saved.bootwait != h_cfg.bootwait ||
		setup_saved.backlight != h_cfg.backlight ||
		setup_saved.autohosoff != h_cfg.autohosoff ||
		setup_saved.autonogc != h_cfg.autonogc ||
		setup_saved.updater2p != h_cfg.updater2p;
}

/* Boolean labels are rendered from actual state, never by slicing the
 * previous string (legacy nyx_generic_onoff_toggle assumes a fixed suffix). */
/* Only persistent setup rows are registered; rebuild clears the bindings. */
static struct {
    lv_obj_t *row, *label, *indicator;
} setup_toggles[3];
static unsigned setup_toggle_count;

static void _setup_attach_toggle(lv_obj_t *row)
{
    if (setup_toggle_count >= sizeof(setup_toggles) / sizeof(setup_toggles[0]))
        return;
    unsigned i = setup_toggle_count++;
    setup_toggles[i].row = row;
    setup_toggles[i].label = lv_obj_get_child(row, NULL);
    setup_toggles[i].indicator = exo_toggle_create(row);
}

static void _setup_bool_label(lv_obj_t *btn, const char *name, bool value)
{
    for (unsigned i = 0; i < setup_toggle_count; ++i)
    {
        if (setup_toggles[i].row != btn) continue;
        lv_label_set_text(setup_toggles[i].label, name);
        exo_toggle_render(setup_toggles[i].indicator, value);
        /* Enabled state is shown by the switch, not by highlighting the row. */
        lv_btn_set_state(btn, LV_BTN_STATE_REL);
        return;
    }
	char text[96];
	s_printf(text, "%s: %s", name, value ? "Enabled" : "Disabled");
	lv_label_set_text(lv_obj_get_child(btn, NULL), text);
	lv_btn_set_state(btn, value ? LV_BTN_STATE_TGL_REL : LV_BTN_STATE_REL);
}

static lv_res_t auto_hos_poweroff_toggle(lv_obj_t *btn)
{
	h_cfg.autohosoff = !h_cfg.autohosoff;
	ini_changes_made = true;
	_setup_bool_label(btn, "Auto HOS Power Off", h_cfg.autohosoff);
	return LV_RES_OK;
}

static lv_res_t auto_nogc_toggle(lv_obj_t *btn)
{
	h_cfg.autonogc = !h_cfg.autonogc;
	ini_changes_made = true;
	_setup_bool_label(btn, "Auto NoGC", h_cfg.autonogc);
	return LV_RES_OK;
}

static lv_res_t _update_r2p_action(lv_obj_t *btn)
{
	h_cfg.updater2p = !h_cfg.updater2p;
	ini_changes_made = true;
	_setup_bool_label(btn, "Update Reboot 2 Payload", h_cfg.updater2p);
	return LV_RES_OK;
}

static void _autoboot_select(unsigned index, bool more)
{
	h_cfg.autoboot = index;
	h_cfg.autoboot_list = more;
	ini_changes_made = true;
	_setup_bool_label(autoboot_btn, "Auto Boot", index != 0);
}

static lv_res_t _autoboot_hide_delay_action(lv_obj_t *btn)
{
	(void)btn;
	exo_open_autoboot_picker(_autoboot_select);
	return LV_RES_OK;
}

static lv_res_t _autoboot_delay_action(lv_obj_t *ddlist)
{
	u32 new_selection = lv_ddlist_get_selected(ddlist);
	if (h_cfg.bootwait != new_selection)
	{
		h_cfg.bootwait = new_selection;
		ini_changes_made = true;
	}

	return LV_RES_OK;
}

static lv_res_t _slider_brightness_action(lv_obj_t * slider)
{
	display_backlight_brightness(lv_slider_get_value(slider) - 20, 0);
	h_cfg.backlight = lv_slider_get_value(slider);
	ini_changes_made = true;

	return LV_RES_OK;
}

#define setup_home_choices exui_setup_home_choices
#define setup_verify_choices exui_setup_verify_choices

static struct {
    lv_obj_t *row, *label, *value;
} setup_choices[3];
static unsigned setup_choice_count;

static void _setup_attach_choice(lv_obj_t *row)
{
    if (setup_choice_count >= sizeof(setup_choices) / sizeof(setup_choices[0]))
        return;
    unsigned i = setup_choice_count++;
    setup_choices[i].row = row;
    setup_choices[i].label = lv_obj_get_child(row, NULL);
    setup_choices[i].value = exo_select_value_create(row);
}
static void _setup_choice_label(lv_obj_t *btn, const char *name, const char *value)
{
    for (unsigned i = 0; i < setup_choice_count; ++i)
    {
        if (setup_choices[i].row != btn) continue;
        lv_label_set_text(setup_choices[i].label, name);
        exo_select_value_render(setup_choices[i].value, value);
        return;
    }
	char text[112];
	s_printf(text, "%s: %s", name, value);
	lv_label_set_text(lv_obj_get_child(btn, NULL), text);
}

static lv_res_t _data_verification_action(lv_obj_t *btn)
{
	n_cfg.verification = (n_cfg.verification + 1) % 4;
	nyx_changes_made = true;
	_setup_choice_label(btn, "Data Verification", setup_verify_choices[n_cfg.verification]);
	return LV_RES_OK;
}

static lv_res_t _entries_columns_action(lv_obj_t *btn)
{
	n_cfg.entries_5_col = !n_cfg.entries_5_col;
	nyx_changes_made = true;
	_setup_choice_label(btn, "Boot entries per page", n_cfg.entries_5_col ? "10" : "8");
	return LV_RES_OK;
}

/* Only editable staged interface fields. The common theme owner is separate
 * from these existing settings; BPMP calibration is not a UI setting. */
static struct {
	u32 home_screen, entries_5_col, verification, timeoffset, timedst;
} interface_saved;
static bool interface_saved_valid;

static void _interface_capture_saved(void)
{
	interface_saved.home_screen = n_cfg.home_screen;
	interface_saved.entries_5_col = n_cfg.entries_5_col;
	interface_saved.verification = n_cfg.verification;
	interface_saved.timeoffset = n_cfg.timeoffset;
	interface_saved.timedst = n_cfg.timedst;
	interface_saved_valid = true;
	nyx_changes_made = false;
}

bool exo_interface_dirty(void)
{
	if (!interface_saved_valid)
		return nyx_changes_made;
	return interface_saved.home_screen != n_cfg.home_screen ||
		interface_saved.entries_5_col != n_cfg.entries_5_col ||
		interface_saved.verification != n_cfg.verification ||
		interface_saved.timeoffset != n_cfg.timeoffset ||
		interface_saved.timedst != n_cfg.timedst;
}

int exo_interface_save(void)
{
	if (create_nyx_config_entry(true))
		return 1;
	_interface_capture_saved();
	return 0;
}

static lv_res_t _save_nyx_options_action(lv_obj_t *btn)
{
	static const char * mbox_btn_map[] = {"\251", "\222OK!", "\251", ""};
	lv_obj_t * mbox = lv_mbox_create(lv_scr_act(), NULL);
	lv_mbox_set_recolor_text(mbox, true);

	int res = !exo_interface_save();

	if (res)
		lv_mbox_set_text(mbox, "#FF8000 Nyx Configuration#\n\n#96FF00 The configuration was saved to sd card!#");
	else
		lv_mbox_set_text(mbox, "#FF8000 Nyx Configuration#\n\n#FFDD00 Failed to save the configuration#\n#FFDD00 to sd card!#");
	lv_mbox_add_btns(mbox, mbox_btn_map, NULL);
	lv_obj_align(mbox, NULL, LV_ALIGN_CENTER, 0, 0);
	lv_obj_set_top(mbox, true);

	return LV_RES_OK;
}

void create_flat_button(lv_obj_t *btn, int color_idx, lv_action_t action)
{
	lv_color_t color = color_idx ? lv_color_hsv_to_rgb(color_idx, 100, 100) : lv_color_hsv_to_rgb(53, 8, 90);
	lv_style_t *btn_onoff_rel_hos_style = malloc(sizeof(lv_style_t));
	lv_style_t *btn_onoff_pr_hos_style  = malloc(sizeof(lv_style_t));
	lv_style_copy(btn_onoff_rel_hos_style, lv_theme_get_current()->btn.rel);
	btn_onoff_rel_hos_style->body.main_color  = color;
	btn_onoff_rel_hos_style->body.grad_color  = btn_onoff_rel_hos_style->body.main_color;
	btn_onoff_rel_hos_style->body.padding.hor = 0;
	btn_onoff_rel_hos_style->body.radius      = 0;

	if (color_idx == 167)
	{
		btn_onoff_rel_hos_style->body.border.color = LV_COLOR_HEX(0x000000);
		btn_onoff_rel_hos_style->body.border.opa = LV_OPA_20;
		btn_onoff_rel_hos_style->body.border.width = 3;
	}

	lv_style_copy(btn_onoff_pr_hos_style, lv_theme_get_current()->btn.pr);
	btn_onoff_pr_hos_style->body.main_color   = color;
	btn_onoff_pr_hos_style->body.grad_color   = btn_onoff_pr_hos_style->body.main_color;
	btn_onoff_pr_hos_style->body.padding.hor  = 0;
	btn_onoff_pr_hos_style->body.border.color = LV_COLOR_HEX(0xFFFFFF);
	btn_onoff_pr_hos_style->body.border.opa   = LV_OPA_50;
	btn_onoff_pr_hos_style->body.border.width = 4;
	btn_onoff_pr_hos_style->body.radius       = 0;

	lv_btn_set_style(btn, LV_BTN_STYLE_REL,     btn_onoff_rel_hos_style);
	lv_btn_set_style(btn, LV_BTN_STYLE_PR,      btn_onoff_pr_hos_style);
	lv_btn_set_style(btn, LV_BTN_STYLE_TGL_REL, btn_onoff_rel_hos_style);
	lv_btn_set_style(btn, LV_BTN_STYLE_TGL_PR,  btn_onoff_pr_hos_style);

	lv_btn_set_fit(btn, false, false);
	lv_obj_set_size(btn, LV_DPI * 7 / 11, LV_DPI * 7 / 11);
	lv_btn_set_toggle(btn, true);

	if (action)
		lv_btn_set_action(btn, LV_BTN_ACTION_CLICK, action);
}

typedef struct _color_test_ctxt
{
	u32 bg;
	u16 hue;
	u8 r;
	u8 g;
	u8 b;

	lv_obj_t *window;
	lv_obj_t *header1;
	lv_obj_t *header2;
	lv_obj_t *label;
	lv_obj_t *icons;
	lv_obj_t *slider;
	lv_obj_t *button;
	lv_obj_t *hue_slider;
	lv_obj_t *hue_label;

	lv_obj_t *r_slider;
	lv_obj_t *r_label;
	lv_obj_t *g_slider;
	lv_obj_t *g_label;
	lv_obj_t *b_slider;
	lv_obj_t *b_label;

	lv_style_t box_style;
	lv_obj_t *box;

	lv_obj_t *btn_reset;
	lv_obj_t *btn_apply;
	lv_obj_t *btn_black;
} color_test_ctxt;

color_test_ctxt color_test;

static void _setup_notice(const char *text)
{
	lv_obj_t *bg = lv_obj_create(lv_scr_act(), NULL);
	lv_obj_set_style(bg, &mbox_darken);
	lv_obj_set_size(bg, LV_HOR_RES, LV_VER_RES);
	lv_obj_t *mbox = lv_mbox_create(bg, NULL);
	lv_obj_set_width(mbox, 650);
	lv_mbox_set_text(mbox, text);
	static const char *map[] = { "OK", "" };
	lv_mbox_add_btns(mbox, map, nyx_mbox_action);
	lv_obj_align(mbox, NULL, LV_ALIGN_CENTER, 0, 0);
	lv_obj_set_top(mbox, true);
}

static lv_res_t _action_win_nyx_colors_save(lv_obj_t *btn)
{
	exui_result result=exo_interface_editor_finish(EXUI_THEME_SAVE);
	if (result!=EXUI_OK)
	{
		_setup_notice(exui_result_text(result));
		return LV_RES_OK;
	}
	exo_interface_tick();
	color_test.window=NULL;
	lv_obj_set_opa_scale(status_bar.mid,LV_OPA_COVER);
	lv_obj_set_click(status_bar.mid,true);
	return nyx_win_close_action(btn);
}

static void _render_nyx_color(bool update_bg)
{
	u32 bg = color_test.bg;
	u16 hue = color_test.hue;

	lv_color_t bgc       = LV_COLOR_HEX(bg);                              // COLOR_HOS_BG.
	lv_color_t bgc_light = LV_COLOR_HEX(bg ? (bg + 0x101010) : 0x2D2D2D); // COLOR_HOS_BG_LIGHT.
	lv_color_t bgc_press = LV_COLOR_HEX(bg ? (bg + 0x232323) : 0x404040); // 0x505050.
	lv_color_t bg_border = LV_COLOR_HEX(bg ? (bg + 0x202020) : 0x3D3D3D); // COLOR_HOS_BG_LIGHTER.
	lv_color_t color     = hue ? lv_color_hsv_to_rgb(hue, 100, 100) : lv_color_hsv_to_rgb(53, 8, 90);
	const exui_theme_snapshot *snapshot=exo_interface_theme_snapshot();
	if (snapshot)
	{
		bgc = LV_COLOR_HEX(snapshot->values.value[EXUI_THEME_BASE]);
		bgc_light = LV_COLOR_HEX(snapshot->values.value[EXUI_THEME_SURFACE]);
		bgc_press = LV_COLOR_HEX(snapshot->values.value[EXUI_THEME_ACTIVE]);
		bg_border = LV_COLOR_HEX(snapshot->values.value[EXUI_THEME_BORDER]);
		color = LV_COLOR_HEX(snapshot->values.value[EXUI_THEME_ACCENT]);
	}

	static lv_style_t btn_tgl_pr_test;
	lv_style_copy(&btn_tgl_pr_test, lv_btn_get_style(color_test.button, LV_BTN_STATE_TGL_PR));
	btn_tgl_pr_test.body.main_color = bgc_press;
	btn_tgl_pr_test.body.grad_color = btn_tgl_pr_test.body.main_color;
	btn_tgl_pr_test.body.border.color = color;
	btn_tgl_pr_test.text.color = color;

	if (update_bg)
	{
		static lv_style_t win_bg_test;
		lv_style_copy(&win_bg_test, lv_win_get_style(color_test.window, LV_WIN_STYLE_BG));
		win_bg_test.body.main_color = bgc;
		win_bg_test.body.grad_color = win_bg_test.body.main_color;
		lv_win_set_style(color_test.window, LV_WIN_STYLE_BG, &win_bg_test);

		static lv_style_t win_hdr_test;
		lv_style_copy(&win_hdr_test, lv_win_get_style(color_test.window, LV_WIN_STYLE_HEADER));
		win_hdr_test.body.main_color = bgc;
		win_hdr_test.body.grad_color = win_hdr_test.body.main_color;
		lv_win_set_style(color_test.window, LV_WIN_STYLE_HEADER, &win_hdr_test);

		static lv_style_t hdr1_bg_test;
		lv_style_copy(&hdr1_bg_test, lv_cont_get_style(color_test.header1));
		hdr1_bg_test.body.main_color = bgc;
		hdr1_bg_test.body.grad_color = hdr1_bg_test.body.main_color;
		lv_cont_set_style(color_test.header1, &hdr1_bg_test);

		static lv_style_t hdr2_bg_test;
		lv_style_copy(&hdr2_bg_test, lv_cont_get_style(color_test.header2));
		hdr2_bg_test.body.main_color = bgc;
		hdr2_bg_test.body.grad_color = hdr2_bg_test.body.main_color;
		lv_cont_set_style(color_test.header2, &hdr2_bg_test);

		static lv_style_t btn_tgl_rel_test;
		lv_style_copy(&btn_tgl_rel_test, lv_btn_get_style(color_test.btn_reset, LV_BTN_STATE_REL));
		btn_tgl_rel_test.body.main_color = bgc_light;
		btn_tgl_rel_test.body.grad_color = btn_tgl_rel_test.body.main_color;
		lv_btn_set_style(color_test.btn_reset, LV_BTN_STATE_REL, &btn_tgl_rel_test);
		lv_btn_set_style(color_test.btn_reset, LV_BTN_STATE_PR, &btn_tgl_pr_test);
		lv_btn_set_style(color_test.btn_apply, LV_BTN_STATE_REL, &btn_tgl_rel_test);
		lv_btn_set_style(color_test.btn_apply, LV_BTN_STATE_PR, &btn_tgl_pr_test);
		lv_btn_set_style(color_test.btn_black, LV_BTN_STATE_REL, &btn_tgl_rel_test);
		lv_btn_set_style(color_test.btn_black, LV_BTN_STATE_PR, &btn_tgl_pr_test);

		static lv_style_t slider_bg;
		lv_style_copy(&slider_bg, lv_slider_get_style(color_test.slider, LV_SLIDER_STYLE_BG));
		slider_bg.body.main_color = bg_border;
		slider_bg.body.grad_color = slider_bg.body.main_color;
		lv_slider_set_style(color_test.hue_slider, LV_SLIDER_STYLE_BG, &slider_bg);
		lv_slider_set_style(color_test.slider,     LV_SLIDER_STYLE_BG, &slider_bg);
		lv_slider_set_style(color_test.r_slider,   LV_SLIDER_STYLE_BG, &slider_bg);
		lv_slider_set_style(color_test.g_slider,   LV_SLIDER_STYLE_BG, &slider_bg);
		lv_slider_set_style(color_test.b_slider,   LV_SLIDER_STYLE_BG, &slider_bg);
	}
	else
	{
		static lv_style_t txt_test;
		lv_style_copy(&txt_test, lv_label_get_style(color_test.label));
		txt_test.text.color = color;
		lv_obj_set_style(color_test.label, &txt_test);
		lv_obj_set_style(color_test.icons, &txt_test);

		static lv_style_t slider_knb;
		lv_style_copy(&slider_knb, lv_slider_get_style(color_test.slider, LV_SLIDER_STYLE_KNOB));
		slider_knb.body.main_color = color;
		slider_knb.body.grad_color = slider_knb.body.main_color;
		lv_slider_set_style(color_test.hue_slider, LV_SLIDER_STYLE_KNOB, &slider_knb);
		lv_slider_set_style(color_test.slider,     LV_SLIDER_STYLE_KNOB, &slider_knb);
		lv_slider_set_style(color_test.r_slider,   LV_SLIDER_STYLE_KNOB, &slider_knb);
		lv_slider_set_style(color_test.g_slider,   LV_SLIDER_STYLE_KNOB, &slider_knb);
		lv_slider_set_style(color_test.b_slider,   LV_SLIDER_STYLE_KNOB, &slider_knb);

		static lv_style_t slider_ind;
		lv_style_copy(&slider_ind, lv_slider_get_style(color_test.slider, LV_SLIDER_STYLE_INDIC));
		slider_ind.body.main_color = hue ? lv_color_hsv_to_rgb(hue, 100, 72) : lv_color_hsv_to_rgb(53, 8, 65);
		slider_ind.body.grad_color = slider_ind.body.main_color;
		lv_slider_set_style(color_test.hue_slider, LV_SLIDER_STYLE_INDIC, &slider_ind);
		lv_slider_set_style(color_test.slider,     LV_SLIDER_STYLE_INDIC, &slider_ind);
		lv_slider_set_style(color_test.r_slider,   LV_SLIDER_STYLE_INDIC, &slider_ind);
		lv_slider_set_style(color_test.g_slider,   LV_SLIDER_STYLE_INDIC, &slider_ind);
		lv_slider_set_style(color_test.b_slider,   LV_SLIDER_STYLE_INDIC, &slider_ind);
	}

	lv_btn_set_style(color_test.button, LV_BTN_STATE_TGL_PR, &btn_tgl_pr_test);
}

static void _show_new_nyx_color(bool update_bg)
{
	exui_result result=exo_interface_editor_legacy(color_test.bg,color_test.hue);
	if (result!=EXUI_OK) {
		_setup_notice(exui_result_text(result));
		return;
	}
	exo_interface_tick();
	_render_nyx_color(update_bg);
}

static lv_res_t _slider_hue_action(lv_obj_t *slider)
{
	if (color_test.hue != lv_slider_get_value(slider))
	{
		color_test.hue = lv_slider_get_value(slider);

		_show_new_nyx_color(false);

		char hue[8];
		s_printf(hue, "%03d", color_test.hue);
		lv_label_set_text(color_test.hue_label, hue);
	}

	return LV_RES_OK;
}

static lv_res_t _slider_r_action(lv_obj_t *slider)
{
	if (color_test.r != lv_slider_get_value(slider))
	{
		color_test.r = lv_slider_get_value(slider);
		color_test.box_style.body.main_color = LV_COLOR_HEX((color_test.r << 16) | (color_test.g << 8) | color_test.b);
		color_test.box_style.body.grad_color = color_test.box_style.body.main_color;
		lv_obj_set_style(color_test.box, &color_test.box_style);

		char shade[8];
		s_printf(shade, "%03d", color_test.r);
		lv_label_set_text(color_test.r_label, shade);
	}

	return LV_RES_OK;
}

static lv_res_t _slider_g_action(lv_obj_t *slider)
{
	if (color_test.g != lv_slider_get_value(slider))
	{
		color_test.g = lv_slider_get_value(slider);
		color_test.box_style.body.main_color = LV_COLOR_HEX((color_test.r << 16) | (color_test.g << 8) | color_test.b);
		color_test.box_style.body.grad_color = color_test.box_style.body.main_color;
		lv_obj_set_style(color_test.box, &color_test.box_style);

		char shade[8];
		s_printf(shade, "%03d", color_test.g);
		lv_label_set_text(color_test.g_label, shade);
	}

	return LV_RES_OK;
}

static lv_res_t _slider_b_action(lv_obj_t *slider)
{
	if (color_test.b != lv_slider_get_value(slider))
	{
		color_test.b = lv_slider_get_value(slider);
		color_test.box_style.body.main_color = LV_COLOR_HEX((color_test.r << 16) | (color_test.g << 8) | color_test.b);
		color_test.box_style.body.grad_color = color_test.box_style.body.main_color;
		lv_obj_set_style(color_test.box, &color_test.box_style);

		char shade[8];
		s_printf(shade, "%03d", color_test.b);
		lv_label_set_text(color_test.b_label, shade);
	}

	return LV_RES_OK;
}

static lv_res_t _preset_bg_apply(lv_obj_t *btn)
{
	color_test.bg = (color_test.r << 16) | (color_test.g << 8) | color_test.b;

	_show_new_nyx_color(true);

	return LV_RES_OK;
}

static lv_res_t _preset_bg_black(lv_obj_t *btn)
{
	color_test.bg = 0;

	_show_new_nyx_color(true);

	return LV_RES_OK;
}

static lv_res_t _preset_bg_reset(lv_obj_t *btn)
{
	color_test.r = 0x2D;
	color_test.g = 0x2D;
	color_test.b = 0x2D;
	color_test.bg = 0x2D2D2D;

	color_test.box_style.body.main_color = LV_COLOR_HEX(color_test.bg);
	color_test.box_style.body.grad_color = color_test.box_style.body.main_color;
	lv_obj_set_style(color_test.box, &color_test.box_style);

	lv_bar_set_value(color_test.r_slider, color_test.r);
	lv_bar_set_value(color_test.g_slider, color_test.g);
	lv_bar_set_value(color_test.b_slider, color_test.b);

	char shade[8];
	s_printf(shade, "%03d", color_test.r);
	lv_label_set_text(color_test.r_label, shade);
	lv_label_set_text(color_test.g_label, shade);
	lv_label_set_text(color_test.b_label, shade);

	_show_new_nyx_color(true);

	return LV_RES_OK;
}

static lv_res_t _preset_hue_action(lv_obj_t *btn)
{
	lv_btn_ext_t *ext = lv_obj_get_ext_attr(btn);

	if (color_test.hue != ext->idx)
	{
		color_test.hue = ext->idx;

		char hue[8];
		s_printf(hue, "%03d", color_test.hue);
		lv_label_set_text(color_test.hue_label, hue);
		lv_bar_set_value(color_test.hue_slider, color_test.hue);

		_show_new_nyx_color(false);
	}

	return LV_RES_OK;
}

static const u16 theme_colors[18] = {
	0, 4, 13, 23, 33, 43, 54, 66, 89, 124, 167, 187, 200, 208, 231, 261, 291, 341
};

lv_res_t _action_win_nyx_colors_close(lv_obj_t * btn)
{
	(void)exo_interface_editor_finish(EXUI_THEME_CANCEL);
	color_test.window=NULL;
	exo_interface_tick();
	lv_obj_set_opa_scale(status_bar.mid, LV_OPA_COVER);
	lv_obj_set_click(status_bar.mid, true);

	return nyx_win_close_action(btn);
}

void exo_theme_editor_cleanup(lv_obj_t *window)
{
	if (color_test.window!=window) return;
	(void)exo_interface_editor_finish(EXUI_THEME_CANCEL);
	color_test.window=NULL;
}

static lv_res_t _restore_nyx_color(lv_obj_t *button)
{
	(void)button;
	exui_result result=exo_interface_editor_restore();
	if (result!=EXUI_OK) { _setup_notice(exui_result_text(result));return LV_RES_OK; }
	const exui_theme_snapshot *snapshot=exo_interface_theme_snapshot();
	color_test.bg=snapshot->values.value[EXUI_THEME_LEGACY_BG];
	color_test.hue=snapshot->values.value[EXUI_THEME_LEGACY_HUE];
	color_test.r=color_test.bg>>16;color_test.g=color_test.bg>>8;color_test.b=color_test.bg;
	lv_bar_set_value(color_test.hue_slider,color_test.hue);
	lv_bar_set_value(color_test.r_slider,color_test.r);
	lv_bar_set_value(color_test.g_slider,color_test.g);
	lv_bar_set_value(color_test.b_slider,color_test.b);
	char text[8];s_printf(text,"%03d",color_test.hue);lv_label_set_text(color_test.hue_label,text);
	s_printf(text,"%03d",color_test.r);lv_label_set_text(color_test.r_label,text);
	s_printf(text,"%03d",color_test.g);lv_label_set_text(color_test.g_label,text);
	s_printf(text,"%03d",color_test.b);lv_label_set_text(color_test.b_label,text);
	color_test.box_style.body.main_color=LV_COLOR_HEX(color_test.bg);
	color_test.box_style.body.grad_color=color_test.box_style.body.main_color;
	lv_obj_set_style(color_test.box,&color_test.box_style);
	exo_interface_tick();_render_nyx_color(true);
	return LV_RES_OK;
}

static lv_obj_t *_editor_button(lv_obj_t *parent, int x, int y, int width,
                               const char *text, lv_action_t action)
{
	lv_obj_t *button = lv_btn_create(parent, NULL);
	lv_btn_set_fit(button, false, false);
	lv_btn_set_layout(button, LV_LAYOUT_OFF);
	lv_obj_set_size(button, width, 44);
	lv_obj_set_pos(button, x, y);
	lv_obj_t *label = lv_label_create(button, NULL);
	lv_obj_set_style(label, &hint_small_style_white);
	lv_label_set_static_text(label, text);
	lv_obj_align(label, NULL, LV_ALIGN_CENTER, 0, 0);
	lv_btn_set_action(button, LV_BTN_ACTION_CLICK, action);
	return button;
}

static lv_res_t _theme_step(lv_obj_t *button)
{
	unsigned id = lv_obj_get_free_num(button);
	lv_obj_t *sliders[] = { color_test.hue_slider, color_test.r_slider,
	                       color_test.g_slider, color_test.b_slider };
	if (id >= 8)
		return LV_RES_OK;
	lv_obj_t *slider = sliders[id / 2];
	int next = lv_slider_get_value(slider) + ((id & 1) ? 1 : -1);
	if (next < lv_slider_get_min_value(slider) || next > lv_slider_get_max_value(slider))
		return LV_RES_OK;
	lv_slider_set_value(slider, next);
	lv_action_t action = lv_slider_get_action(slider);
	return action ? action(slider) : LV_RES_OK;
}

static lv_res_t _create_window_nyx_colors(lv_obj_t *btn)
{
	(void)btn;
	exui_result result=exo_interface_editor_begin();
	if (result!=EXUI_OK) { _setup_notice(exui_result_text(result));return LV_RES_OK; }
	lv_obj_t *win = exo_create_detail_window("Setup / Color Theme", _action_win_nyx_colors_close);
	if (!win) { (void)exo_interface_editor_finish(EXUI_THEME_CANCEL);return LV_RES_OK; }
	lv_win_add_btn(win, NULL, SYMBOL_SAVE" Save", _action_win_nyx_colors_save);
	lv_win_add_btn(win, NULL, SYMBOL_REFRESH" Restore previous", _restore_nyx_color);
	color_test.window = win;
	lv_win_set_layout(win, LV_LAYOUT_OFF);
	lv_obj_t *content = lv_win_get_content(win);
	lv_page_set_scrl_fit(content, false, false);
	lv_page_set_scrl_height(content, 572);

	// Set current theme colors.
	const exui_theme_snapshot *snapshot=exo_interface_theme_snapshot();
	color_test.bg = snapshot->values.value[EXUI_THEME_LEGACY_BG];
	color_test.hue = snapshot->values.value[EXUI_THEME_LEGACY_HUE];
	u32 bg = color_test.bg;
	color_test.r = (bg >> 16) & 0xFF;
	color_test.g = (bg >>  8) & 0xFF;
	color_test.b = (bg >>  0) & 0xFF;

	lv_style_copy(&color_test.box_style, &lv_style_plain_color);
	color_test.box_style.body.main_color = LV_COLOR_HEX(color_test.bg);
	color_test.box_style.body.grad_color = color_test.box_style.body.main_color;
	color_test.box_style.body.border.color = LV_COLOR_HEX(0xFFFFFF);
	color_test.box_style.body.border.opa   = LV_OPA_20;
	color_test.box_style.body.border.width = 2;

	// Create container to keep content inside.
	lv_obj_t *h1 = lv_cont_create(content, NULL);
	lv_cont_set_fit(h1, false, false);
	lv_cont_set_layout(h1, LV_LAYOUT_OFF);
	lv_obj_set_size(h1, 940, 100);
	lv_obj_set_pos(h1, 24, 8);
	color_test.header1 = h1;

	lv_obj_t *acc_label = lv_label_create(h1, NULL);
	lv_label_set_static_text(acc_label, "Accent color:");

	// Create color preset buttons.
	lv_obj_t *color_btn = lv_btn_create(h1, NULL);
	lv_btn_ext_t *ext = lv_obj_get_ext_attr(color_btn);
	ext->idx = theme_colors[0];
	create_flat_button(color_btn, ext->idx, _preset_hue_action);
	lv_btn_set_toggle(color_btn, false);
	lv_obj_set_size(color_btn, 46, 44);
	lv_obj_set_pos(color_btn, 0, 36);
	lv_obj_t *color_btn2;

	for (u32 i = 1; i < ARRAY_SIZE(theme_colors); i++)
	{
		color_btn2 = lv_btn_create(h1, NULL);
		ext = lv_obj_get_ext_attr(color_btn2);
		ext->idx = theme_colors[i];
		create_flat_button(color_btn2, ext->idx, _preset_hue_action);
		lv_btn_set_toggle(color_btn2, false);
		lv_obj_set_size(color_btn2, 46, 44);
		lv_obj_set_pos(color_btn2, i * 52, 36);
		color_btn = color_btn2;
	}

	lv_obj_set_pos(acc_label, 0, 4);

	// Create hue slider.
	lv_obj_t *h_slider = lv_slider_create(content, NULL);
	lv_obj_set_width(h_slider, LV_DPI * 213 / 20);
	lv_obj_set_height(h_slider, LV_DPI * 4 / 10);
	lv_bar_set_range(h_slider, 0, 359);
	lv_bar_set_value(h_slider, color_test.hue);
	lv_slider_set_action(h_slider, _slider_hue_action);
	lv_obj_set_size(h_slider, 300, 28);
	lv_obj_set_pos(h_slider, 180, 126);
	color_test.hue_slider = h_slider;

	// Create hue label.
	lv_obj_t *hue_text_label = lv_label_create(content, NULL);
	lv_obj_set_pos(hue_text_label, 492, 126);
	char txt[8];
	s_printf(txt, "%03d", color_test.hue);
	lv_label_set_text(hue_text_label, txt);
	color_test.hue_label = hue_text_label;

	lv_obj_t *bg_label = lv_label_create(content, NULL);
	lv_label_set_static_text(bg_label, "Theme color:");
	lv_obj_set_pos(bg_label, 24, 185);

	// Create red slider.
	lv_obj_t *r_slider = lv_slider_create(content, NULL);
	lv_obj_set_width(r_slider, LV_DPI * 85 / 16);
	lv_obj_set_height(r_slider, LV_DPI * 4 / 10);
	lv_bar_set_range(r_slider, 0, 255);
	lv_bar_set_value(r_slider, color_test.r);
	lv_slider_set_action(r_slider, _slider_r_action);
	lv_obj_set_size(r_slider, 300, 28);
	lv_obj_set_pos(r_slider, 180, 236);
	color_test.r_slider = r_slider;

	// Create red label.
	lv_obj_t *r_text_label = lv_label_create(content, NULL);
	lv_obj_set_pos(r_text_label, 492, 236);
	s_printf(txt, "%03d", color_test.r);
	lv_label_set_text(r_text_label, txt);
	color_test.r_label = r_text_label;

	// Create green slider.
	lv_obj_t *g_slider = lv_slider_create(content, r_slider);
	lv_bar_set_value(g_slider, color_test.g);
	lv_slider_set_action(g_slider, _slider_g_action);
	lv_obj_set_pos(g_slider, 180, 296);
	color_test.g_slider = g_slider;

	// Create green label.
	lv_obj_t *g_text_label = lv_label_create(content, NULL);
	lv_obj_set_pos(g_text_label, 492, 296);
	s_printf(txt, "%03d", color_test.g);
	lv_label_set_text(g_text_label, txt);
	color_test.g_label = g_text_label;

	// Create blue slider.
	lv_obj_t *b_slider = lv_slider_create(content, r_slider);
	lv_bar_set_value(b_slider, color_test.b);
	lv_slider_set_action(b_slider, _slider_b_action);
	lv_obj_set_pos(b_slider, 180, 356);
	color_test.b_slider = b_slider;

	// Create blue label.
	lv_obj_t *b_text_label = lv_label_create(content, NULL);
	lv_obj_set_pos(b_text_label, 492, 356);
	s_printf(txt, "%03d", color_test.b);
	lv_label_set_text(b_text_label, txt);
	color_test.b_label = b_text_label;

	// Create theme color box.
	lv_obj_t * bg_box = lv_obj_create(content, NULL);
	lv_obj_set_size(bg_box, 130, 54);
	lv_obj_set_pos(bg_box, 24, 418);
	lv_obj_set_style(bg_box, &color_test.box_style);
	color_test.box = bg_box;

	// Create theme color buttons.
	lv_obj_t *btn_reset = lv_btn_create(content, NULL);
	lv_obj_t *label_btn = lv_label_create(btn_reset, NULL);
	lv_label_set_static_text(label_btn, SYMBOL_REFRESH" Grey");
	lv_btn_set_fit(btn_reset, false, true);
	lv_obj_set_width(btn_reset, 160);
	lv_btn_set_action(btn_reset, LV_BTN_ACTION_CLICK, _preset_bg_reset);
	lv_obj_set_pos(btn_reset, 174, 418);
	color_test.btn_reset = btn_reset;

	lv_obj_t *btn_black = lv_btn_create(content, btn_reset);
	label_btn = lv_label_create(btn_black, NULL);
	lv_label_set_static_text(label_btn, SYMBOL_BRIGHTNESS" Black");
	lv_btn_set_action(btn_black, LV_BTN_ACTION_CLICK, _preset_bg_black);
	lv_obj_set_pos(btn_black, 352, 418);
	color_test.btn_black = btn_black;

	lv_obj_t *btn_apply = lv_btn_create(content, btn_reset);
	label_btn = lv_label_create(btn_apply, NULL);
	lv_label_set_static_text(label_btn, SYMBOL_LIST" Custom Color");
	lv_obj_set_width(btn_apply, 350);
	lv_btn_set_action(btn_apply, LV_BTN_ACTION_CLICK, _preset_bg_apply);
	lv_obj_set_pos(btn_apply, 174, 481);
	color_test.btn_apply = btn_apply;

	// Create sample text.
	lv_obj_t *h2 = lv_cont_create(content, NULL);
	lv_cont_set_fit(h2, false, false);
	lv_cont_set_layout(h2, LV_LAYOUT_OFF);
	lv_obj_set_size(h2, 260, 400);
	lv_obj_set_pos(h2, 690, 122);
	color_test.header2 = h2;

	lv_obj_t *lbl_sample = lv_label_create(h2, NULL);
	lv_label_set_static_text(lbl_sample, "Live preview");

	lv_obj_t *lbl_test = lv_label_create(h2, NULL);
	lv_label_set_long_mode(lbl_test, LV_LABEL_LONG_BREAK);
	lv_label_set_static_text(lbl_test,
		"Boot Manager\nSetup Utility\nStorage Manager");
	lv_obj_set_width(lbl_test, 228);
	lv_obj_set_pos(lbl_sample, 16, 16);
	lv_obj_set_pos(lbl_test, 16, 62);
	color_test.label = lbl_test;

	// Create sample icons.
	lv_obj_t *lbl_icons = lv_label_create(h2, NULL);
	lv_label_set_static_text(lbl_icons,
		SYMBOL_BRIGHTNESS " " SYMBOL_CHARGE " " SYMBOL_FILE " " SYMBOL_DRIVE);
	lv_obj_set_pos(lbl_icons, 16, 210);
	color_test.icons = lbl_icons;

	// Create sample slider.
	lv_obj_t *slider_test = lv_slider_create(h2, NULL);
	lv_obj_set_size(slider_test, 228, 24);
	lv_obj_set_pos(slider_test, 16, 264);
	lv_obj_set_click(slider_test, false);
	lv_bar_set_value(slider_test, 60);
	color_test.slider = slider_test;

	// Create sample button.
	lv_obj_t *btn_test = lv_btn_create(h2, NULL);
	lv_btn_set_state(btn_test, LV_BTN_STATE_TGL_PR);
	lv_label_set_static_text(lv_label_create(btn_test, NULL), "Selected entry");
	lv_btn_set_fit(btn_test, false, true);
	lv_obj_set_width(btn_test, 228);
	lv_obj_set_pos(btn_test, 16, 320);
	lv_obj_set_click(btn_test, false);
	color_test.button = btn_test;

	static const char *names[] = { "Accent hue", "Red", "Green", "Blue" };
	static const int ys[] = { 118, 228, 288, 348 };
	for (unsigned i = 0; i < 4; ++i)
	{
		lv_obj_t *name = lv_label_create(content, NULL);
		lv_obj_set_style(name, &hint_small_style_white);
		lv_label_set_static_text(name, names[i]);
		lv_obj_set_pos(name, 24, ys[i] + 8);
		for (unsigned plus = 0; plus < 2; ++plus)
		{
			lv_obj_t *step = _editor_button(content, 550 + plus * 58, ys[i], 48,
			                                plus ? "+" : "-", _theme_step);
			lv_obj_set_free_num(step, i * 2 + plus);
		}
	}
	_render_nyx_color(true);

	lv_obj_set_opa_scale(status_bar.mid, LV_OPA_0);
	lv_obj_set_click(status_bar.mid, false);

	return LV_RES_OK;
}

typedef struct _time_edit_obj_t
{
	lv_obj_t *year;
	lv_obj_t *month;
	lv_obj_t *day;
	lv_obj_t *hour;
	lv_obj_t *min;
} time_edit_obj_t;

time_edit_obj_t clock_ctxt;

static bool clock_draft_dst;

static lv_res_t _action_clock_edit(lv_obj_t *btns, const char * txt)
{
	int btn_idx = lv_btnm_get_pressed(btns);

	if (btn_idx == 1)
	{
		n_cfg.timedst = clock_draft_dst;
		max77620_rtc_set_auto_dst(n_cfg.timedst);
		rtc_time_t time;
		max77620_rtc_get_time(&time);
		u32 epoch = max77620_rtc_date_to_epoch(&time);

		u32 year  = lv_roller_get_selected(clock_ctxt.year) + CLOCK_MIN_YEAR;
		u32 month = lv_roller_get_selected(clock_ctxt.month) + 1;
		u32 day   = lv_roller_get_selected(clock_ctxt.day) + 1;
		u32 hour  = lv_roller_get_selected(clock_ctxt.hour);
		u32 min   = lv_roller_get_selected(clock_ctxt.min);

		switch (month)
		{
		case 2:
			if (day > (!(year % 4) ? 29 : 28))
				day = !(year % 4) ? 29 : 28;
			break;
		case 4:
		case 6:
		case 9:
		case 11:
			if (day > 30)
				day = 30;
			break;
		}

		time.year  = year;
		time.month = month;
		time.day   = day;
		time.hour  = hour;
		time.min   = min;

		u32 new_epoch = max77620_rtc_date_to_epoch(&time);

		// Stored in u32 and allow overflow for integer offset casting.
		n_cfg.timeoffset = new_epoch - epoch;

		// If canceled set 1 for invalidating first boot clock edit.
		if (!n_cfg.timeoffset)
		{
			n_cfg.timeoffset = 1;
			max77620_rtc_set_epoch_offset(0);
		}
		else
		{
			// Adjust for DST between 28 march and 28 october.
			// Good enough to cover all years as week info is not valid.
			u16 md = (time.month << 8) | time.day;
			if (n_cfg.timedst && md >= 0x31C && md < 0xA1C)
				n_cfg.timeoffset -= 3600; // Store time in non DST.
			max77620_rtc_set_epoch_offset((int)n_cfg.timeoffset);
		}

		nyx_changes_made = true;
	}

	nyx_mbox_action(btns, txt);

	return LV_RES_INV;
}

static lv_res_t _action_clock_edit_save(lv_obj_t *btns, const char * txt)
{
	_action_clock_edit(btns, txt);

	// Save if changes were made.
	if (exo_interface_dirty())
		_save_nyx_options_action(NULL);

	return LV_RES_INV;
}

static lv_res_t _action_auto_dst_toggle(lv_obj_t *btn)
{
	clock_draft_dst = !clock_draft_dst;

	if (!clock_draft_dst)
		lv_btn_set_state(btn, LV_BTN_STATE_REL);
	else
		lv_btn_set_state(btn, LV_BTN_STATE_TGL_REL);

	nyx_generic_onoff_toggle(btn);

	return LV_RES_OK;
}

static const u32 month_days[12] = { 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

static lv_res_t _action_date_validation(lv_obj_t *roller)
{
	u32 year  = lv_roller_get_selected(clock_ctxt.year) + CLOCK_MIN_YEAR;
	u32 month = lv_roller_get_selected(clock_ctxt.month) + 1;
	u32 day   = lv_roller_get_selected(clock_ctxt.day) + 1;

	// Adjust max day based on year and month.
	u32 max_mon_day = month_days[month - 1];
	u32 max_feb_day = !(year % 4) ? 29 : 28;
	if (month == 2 && day > max_feb_day)
		lv_roller_set_selected(clock_ctxt.day, max_feb_day - 1, false);
	else if (day > max_mon_day)
		lv_roller_set_selected(clock_ctxt.day, max_mon_day - 1, false);

	return LV_RES_OK;
}

static lv_res_t _clock_step(lv_obj_t *button)
{
	unsigned id = lv_obj_get_free_num(button);
	lv_obj_t *fields[] = { clock_ctxt.year, clock_ctxt.month, clock_ctxt.day,
	                       clock_ctxt.hour, clock_ctxt.min };
	static const unsigned counts[] = { CLOCK_MAX_YEAR - CLOCK_MIN_YEAR + 1, 12, 31, 24, 60 };
	if (id >= 10)
		return LV_RES_OK;
	unsigned field = id / 2;
	int next = (int)lv_roller_get_selected(fields[field]) + ((id & 1) ? 1 : -1);
	if (next < 0 || next >= (int)counts[field])
		return LV_RES_OK;
	lv_roller_set_selected(fields[field], next, false);
	_action_date_validation(fields[field]);
	return LV_RES_OK;
}

static lv_res_t _create_mbox_clock_edit(lv_obj_t *btn)
{
	clock_draft_dst = n_cfg.timedst != 0;
	static lv_style_t mbox_style;
	lv_theme_t *th = lv_theme_get_current();
	lv_style_copy(&mbox_style, th->mbox.bg);
	mbox_style.body.padding.inner = LV_DPI / 10;

	lv_obj_t *dark_bg = lv_obj_create(lv_scr_act(), NULL);
	lv_obj_set_style(dark_bg, &mbox_darken);
	lv_obj_set_size(dark_bg, LV_HOR_RES, LV_VER_RES);

	static const char *mbox_btn_map[] = { "\251", "\222Done", "\222Cancel", "\251", "" };
	lv_obj_t *mbox = lv_mbox_create(dark_bg, NULL);
	lv_mbox_set_style(mbox, LV_MBOX_STYLE_BG, &mbox_style);
	lv_mbox_set_recolor_text(mbox, true);
	lv_obj_set_width(mbox, 1040);

	lv_mbox_set_text(mbox, "Set local date and time\n"
						   "Used in all file operations and menu.\n"
						   "This doesn't alter the actual HW clock!");

	lv_obj_t *padding = lv_cont_create(mbox, NULL);
	lv_cont_set_fit(padding, true, false);
	lv_cont_set_style(padding, &lv_style_transp);
	lv_obj_set_height(padding, LV_DPI / 10);

	// Get current time.
	rtc_time_t time;
	max77620_rtc_get_time_adjusted(&time);

	// Normalize year if out of range.
	if (time.year < CLOCK_MIN_YEAR)
		time.year = CLOCK_MIN_YEAR;
	else if (time.year > CLOCK_MAX_YEAR)
		time.year = CLOCK_MAX_YEAR;

	time.year -= CLOCK_MIN_YEAR;

	lv_obj_t *h1 = lv_cont_create(mbox, NULL);
	lv_cont_set_fit(h1, false, false);
	lv_cont_set_layout(h1, LV_LAYOUT_OFF);
	lv_cont_set_style(h1, &lv_style_transp);
	lv_obj_set_size(h1, 940, 220);

	// Create year roller.
	lv_obj_t *roller_year = lv_roller_create(h1, NULL);
	lv_roller_set_options(roller_year, CLOCK_YEARLIST);
	lv_roller_set_selected(roller_year, time.year, false);
	lv_roller_set_visible_row_count(roller_year, 3);
	lv_roller_set_action(roller_year, _action_date_validation);
	clock_ctxt.year = roller_year;

	// Create month roller.
	lv_obj_t *roller_month = lv_roller_create(h1, roller_year);
	lv_roller_set_options(roller_month,
		"January\n"
		"February\n"
		"March\n"
		"April\n"
		"May\n"
		"June\n"
		"July\n"
		"August\n"
		"September\n"
		"October\n"
		"November\n"
		"December");
	lv_roller_set_selected(roller_month, time.month - 1, false);
	lv_roller_set_action(roller_month, _action_date_validation);
	clock_ctxt.month = roller_month;

	// Create day roller.
	static char days[256];
	days[0] = 0;
	for (u32 i = 1; i < 32; i++)
		s_printf(days + strlen(days), " %d \n", i);
	days[strlen(days) - 1] = 0;
	lv_obj_t *roller_day = lv_roller_create(h1, roller_year);
	lv_roller_set_options(roller_day, days);
	lv_roller_set_selected(roller_day, time.day - 1, false);
	lv_roller_set_action(roller_day, _action_date_validation);
	clock_ctxt.day = roller_day;

	// Create hours roller.
	static char hours[256];
	hours[0] = 0;
	for (u32 i = 0; i < 24; i++)
		s_printf(hours + strlen(hours), " %d \n", i);
	hours[strlen(hours) - 1] = 0;
	lv_obj_t *roller_hour = lv_roller_create(h1, roller_year);
	lv_roller_set_options(roller_hour, hours);
	lv_roller_set_selected(roller_hour, time.hour, false);
	clock_ctxt.hour = roller_hour;

	// Create minutes roller.
	static char minutes[512];
	minutes[0] = 0;
	for (u32 i = 0; i < 60; i++)
		s_printf(minutes + strlen(minutes), " %02d \n", i);
	minutes[strlen(minutes) - 1] = 0;
	lv_obj_t *roller_minute = lv_roller_create(h1, roller_year);
	lv_roller_set_options(roller_minute, minutes);
	lv_roller_set_selected(roller_minute, time.min, false);
	clock_ctxt.min = roller_minute;

	/* Five aligned fields, each operable by touch or D-pad button focus. */
	lv_obj_t *fields[] = { clock_ctxt.year, clock_ctxt.month, clock_ctxt.day,
	                       clock_ctxt.hour, clock_ctxt.min };
	static const char *names[] = { "Year", "Month", "Day", "Hour", "Minute" };
	for (unsigned i = 0; i < 5; ++i)
	{
		int x = 10 + i * 184;
		lv_obj_t *name = lv_label_create(h1, NULL);
		lv_obj_set_style(name, &hint_small_style_white);
		lv_label_set_static_text(name, names[i]);
		lv_obj_set_pos(name, x, 0);
		lv_roller_set_visible_row_count(fields[i], 1);
		lv_obj_set_width(fields[i], 174);
		lv_obj_set_pos(fields[i], x, 32);
		for (unsigned plus = 0; plus < 2; ++plus)
		{
			lv_obj_t *step = _editor_button(h1, x + plus * 90, 166, 80,
			                                plus ? "+" : "-", _clock_step);
			lv_obj_set_free_num(step, i * 2 + plus);
		}
	}
	_action_date_validation(clock_ctxt.day);
	// Add DST option.
	lv_obj_t *btn_dst = lv_btn_create(mbox, NULL);
	nyx_create_onoff_button(th, h1, btn_dst, SYMBOL_BRIGHTNESS" Auto Daylight Saving Time", _action_auto_dst_toggle, true);
	if (clock_draft_dst)
		lv_btn_set_state(btn_dst, LV_BTN_STATE_TGL_REL);
	nyx_generic_onoff_toggle(btn_dst);

	// If btn is empty, save options also because it was launched from boot.
	lv_mbox_add_btns(mbox, mbox_btn_map, btn ? _action_clock_edit : _action_clock_edit_save);

	lv_obj_align(mbox, NULL, LV_ALIGN_CENTER, 0, 0);
	lv_obj_set_top(mbox, true);

	return LV_RES_OK;
}

void first_time_clock_edit(void *param)
{
	_create_mbox_clock_edit(NULL);
}

static lv_res_t _joycon_info_dump_action(lv_obj_t * btn)
{
	FIL fp;
	int error = 0;
	int cal_error = 0;
	bool is_l_hos = false;
	bool is_r_hos = false;
	u32 joycon_found = 0;
	bool nx_hoag = fuse_read_hw_type() == FUSE_NX_HW_TYPE_HOAG;
	jc_gamepad_rpt_t *jc_pad = jc_get_bt_pairing_info(&is_l_hos, &is_r_hos);

	char *data = (char *)malloc(SZ_16K);
	char *txt_buf = (char *)malloc(SZ_4K);

	if (!nx_hoag && !jc_pad)
		error = 255;

	// Try 2 times to get factory calibration data.
	for (u32 i = 0; i < 2; i++)
	{
		if (!error)
			cal_error = hos_dump_cal0();
		if (!cal_error)
			break;
	}

	if (cal_error && nx_hoag)
		error = cal_error;

	if (error)
		goto disabled_or_cal0_issue;

	if (nx_hoag)
		goto save_data;

	// Count valid joycon.
	joycon_found = jc_pad->bt_conn_l.type ? 1 : 0;
	if (jc_pad->bt_conn_r.type)
		joycon_found++;

	// Reset PC based for dumping.
	jc_pad->bt_conn_l.type = is_l_hos ? jc_pad->bt_conn_l.type : 0;
	jc_pad->bt_conn_r.type = is_r_hos ? jc_pad->bt_conn_r.type : 0;

save_data:
	error = sd_mount() ? 5 : 0;

	if (!error)
	{
		nx_emmc_cal0_t *cal0 = (nx_emmc_cal0_t *)cal0_buf;

		f_mkdir("switchroot");

		if (!nx_hoag)
		{
			// Save binary dump.
			memcpy(data, &jc_pad->bt_conn_l, sizeof(jc_bt_conn_t));
			memcpy(data + sizeof(jc_bt_conn_t), &jc_pad->bt_conn_r, sizeof(jc_bt_conn_t));

			error = sd_save_to_file((u8 *)data, sizeof(jc_bt_conn_t) * 2, "switchroot/joycon_mac.bin") ? 4 : 0;

			// Save readable dump.
			data[0] = 0;
			for (u32 i = 0; i < 2; i++)
			{
				jc_bt_conn_t *bt = !i ? &jc_pad->bt_conn_l : &jc_pad->bt_conn_r;
				s_printf(data + strlen(data),
					"[joycon_0%d]\ntype=%d\nmac=%02X:%02X:%02X:%02X:%02X:%02X\n"
					"host=%02X:%02X:%02X:%02X:%02X:%02X\n"
					"ltk=%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X%02X\n\n",
					i, bt->type, bt->mac[0], bt->mac[1], bt->mac[2], bt->mac[3], bt->mac[4], bt->mac[5],
					bt->host_mac[0], bt->host_mac[1], bt->host_mac[2], bt->host_mac[3], bt->host_mac[4], bt->host_mac[5],
					bt->ltk[0], bt->ltk[1], bt->ltk[2], bt->ltk[3], bt->ltk[4], bt->ltk[5], bt->ltk[6], bt->ltk[7],
					bt->ltk[8], bt->ltk[9], bt->ltk[10], bt->ltk[11], bt->ltk[12], bt->ltk[13], bt->ltk[14], bt->ltk[15]);
			}

			if (!error)
				error = f_open(&fp, "switchroot/joycon_mac.ini", FA_WRITE | FA_CREATE_ALWAYS) ? 4 : 0;
			if (!error)
			{
				f_puts(data, &fp);
				f_close(&fp);
			}

			// Save IMU Calibration data.
			if (!error && !cal_error)
			{
				s_printf(data,
					"imu_type=%d\n\n"
					"acc_cal_off_x=0x%X\n"
					"acc_cal_off_y=0x%X\n"
					"acc_cal_off_z=0x%X\n"
					"acc_cal_scl_x=0x%X\n"
					"acc_cal_scl_y=0x%X\n"
					"acc_cal_scl_z=0x%X\n\n"

					"gyr_cal_off_x=0x%X\n"
					"gyr_cal_off_y=0x%X\n"
					"gyr_cal_off_z=0x%X\n"
					"gyr_cal_scl_x=0x%X\n"
					"gyr_cal_scl_y=0x%X\n"
					"gyr_cal_scl_z=0x%X\n\n"

					"device_bt_mac=%02X:%02X:%02X:%02X:%02X:%02X\n",
					cal0->console_6axis_sensor_type,
					cal0->acc_offset[0],  cal0->acc_offset[1],  cal0->acc_offset[2],
					cal0->acc_scale[0],   cal0->acc_scale[1],   cal0->acc_scale[2],
					cal0->gyro_offset[0], cal0->gyro_offset[1], cal0->gyro_offset[2],
					cal0->gyro_scale[0],  cal0->gyro_scale[1],  cal0->gyro_scale[2],
					cal0->bd_mac[0], cal0->bd_mac[1], cal0->bd_mac[2], cal0->bd_mac[3], cal0->bd_mac[4], cal0->bd_mac[5]);

				error = f_open(&fp, "switchroot/switch.cal", FA_WRITE | FA_CREATE_ALWAYS) ? 4 : 0;
				if (!error)
				{
					f_puts(data, &fp);
					f_close(&fp);
				}
			}
		}
		else
		{
			jc_calib_t *stick_cal_l = (jc_calib_t *)cal0->analog_stick_cal_l;
			jc_calib_t *stick_cal_r = (jc_calib_t *)cal0->analog_stick_cal_r;

			// Save Lite Gamepad and IMU Calibration data.
			// Actual max/min are right/left and up/down offsets.
			// Sticks: 0x23: H1 (Hosiden), 0x25: H5 (Hosiden), 0x41: F1 (FIT), ?add missing?
			s_printf(data,
				"lite_cal_l_type=0x%X\n"
				"lite_cal_lx_lof=0x%X\n"
				"lite_cal_lx_cnt=0x%X\n"
				"lite_cal_lx_rof=0x%X\n"
				"lite_cal_ly_dof=0x%X\n"
				"lite_cal_ly_cnt=0x%X\n"
				"lite_cal_ly_uof=0x%X\n\n"

				"lite_cal_r_type=0x%X\n"
				"lite_cal_rx_lof=0x%X\n"
				"lite_cal_rx_cnt=0x%X\n"
				"lite_cal_rx_rof=0x%X\n"
				"lite_cal_ry_dof=0x%X\n"
				"lite_cal_ry_cnt=0x%X\n"
				"lite_cal_ry_uof=0x%X\n\n"

				"imu_type=%d\n\n"
				"acc_cal_off_x=0x%X\n"
				"acc_cal_off_y=0x%X\n"
				"acc_cal_off_z=0x%X\n"
				"acc_cal_scl_x=0x%X\n"
				"acc_cal_scl_y=0x%X\n"
				"acc_cal_scl_z=0x%X\n\n"

				"gyr_cal_off_x=0x%X\n"
				"gyr_cal_off_y=0x%X\n"
				"gyr_cal_off_z=0x%X\n"
				"gyr_cal_scl_x=0x%X\n"
				"gyr_cal_scl_y=0x%X\n"
				"gyr_cal_scl_z=0x%X\n\n"

				"device_bt_mac=%02X:%02X:%02X:%02X:%02X:%02X\n",
				cal0->analog_stick_type_l,
				stick_cal_l->x_min, stick_cal_l->x_center, stick_cal_l->x_max,
				stick_cal_l->y_min, stick_cal_l->y_center, stick_cal_l->y_max,
				cal0->analog_stick_type_r,
				stick_cal_r->x_min, stick_cal_r->x_center, stick_cal_r->x_max,
				stick_cal_r->y_min, stick_cal_r->y_center, stick_cal_r->y_max,
				cal0->console_6axis_sensor_type,
				cal0->acc_offset[0],  cal0->acc_offset[1],  cal0->acc_offset[2],
				cal0->acc_scale[0],   cal0->acc_scale[1],   cal0->acc_scale[2],
				cal0->gyro_offset[0], cal0->gyro_offset[1], cal0->gyro_offset[2],
				cal0->gyro_scale[0],  cal0->gyro_scale[1],  cal0->gyro_scale[2],
				cal0->bd_mac[0], cal0->bd_mac[1], cal0->bd_mac[2], cal0->bd_mac[3], cal0->bd_mac[4], cal0->bd_mac[5]);
			if (!error)
				error = f_open(&fp, "switchroot/switch.cal", FA_WRITE | FA_CREATE_ALWAYS) ? 4 : 0;
			if (!error)
			{
				f_puts(data, &fp);
				f_close(&fp);
			}
		}

		sd_unmount();
	}

disabled_or_cal0_issue:;
	lv_obj_t *dark_bg = lv_obj_create(lv_scr_act(), NULL);
	lv_obj_set_style(dark_bg, &mbox_darken);
	lv_obj_set_size(dark_bg, LV_HOR_RES, LV_VER_RES);

	static const char *mbox_btn_map[] = { "\251", "\222OK", "\251", "" };
	lv_obj_t * mbox = lv_mbox_create(dark_bg, NULL);
	lv_mbox_set_recolor_text(mbox, true);
	lv_obj_set_width(mbox, LV_HOR_RES / 9 * 5);

	if (!error)
	{
		if (!nx_hoag)
		{
			s_printf(txt_buf,
				"Dumping to SD card finished!\n"
				"Saved to: #C7EA46 switchroot/joycon_mac.[bin/ini]#\n\n");

			bool success = true;

			// Check if pairing info was found.
			if (joycon_found == 2)
				strcat(txt_buf, "#C7EA46 Success!#\n#C7EA46 Found 2 out of 2 Joy-Con pairing data!#\n");
			else
			{
				s_printf(txt_buf + strlen(txt_buf), "#FF8000 Failed!#\n#FF8000 Warning:# Found #FFDD00 %d out of 2# pairing data!\n", joycon_found);
				success = false;
			}

			// Check if pairing was done in HOS.
			if (is_l_hos && is_r_hos)
				strcat(txt_buf, "#C7EA46 Both pairing data are HOS based!#");
			else if (!is_l_hos && is_r_hos)
			{
				strcat(txt_buf, "#FF8000 Warning:# #FFDD00 Left# pairing data is not HOS based!");
				success = false;
			}
			else if (is_l_hos && !is_r_hos)
			{
				strcat(txt_buf, "#FF8000 Warning:# #FFDD00 Right# pairing data is not HOS based!");
				success = false;
			}
			else
			{
				strcat(txt_buf, "#FF8000 Warning:# #FFDD00 No# pairing data is HOS based!");
				success = false;
			}

			if (!success)
				strcat(txt_buf,
					"\n\n#FFDD00 Make sure that both Joy-Con are connected,#\n"
					"#FFDD00 and that you paired them in HOS!#");

			if (cal_error)
				s_printf(txt_buf + strlen(txt_buf), "\n\n#FF8000 Warning: Failed (%d) to get IMU calibration!#", cal_error);
		}
		else
		{
			s_printf(txt_buf,
				"Dumping to SD card finished!\n"
				"Saved to: #C7EA46 switchroot/switch.cal#\n\n");
			strcat(txt_buf, "#C7EA46 Success!#\n#C7EA46 Found Lite Gamepad data!#\n");
		}
	}
	else
	{
		if (!nx_hoag)
			s_printf(txt_buf, "#FFDD00 Failed to dump Joy-Con pairing info!#\n#FFDD00 Error: %d#", error);
		else
			s_printf(txt_buf, "#FFDD00 Failed to get Lite Gamepad info!#\n#FFDD00 Error: %d#", error);
	}

	lv_mbox_set_text(mbox, txt_buf);

	lv_mbox_add_btns(mbox, mbox_btn_map, nyx_mbox_action); // Important. After set_text.

	lv_obj_align(mbox, NULL, LV_ALIGN_CENTER, 0, 0);
	lv_obj_set_top(mbox, true);

	free(txt_buf);
	free(data);

	return LV_RES_OK;
}

static lv_res_t _home_screen_action(lv_obj_t *btn)
{
	n_cfg.home_screen = (n_cfg.home_screen + 1) % 4;
	nyx_changes_made = true;
	_setup_choice_label(btn, "Startup Screen", setup_home_choices[n_cfg.home_screen]);
	return LV_RES_OK;
}

/* Setup routes are persistent: changing section never rebuilds controls or
 * loses pending configuration values. All native setting handlers stay intact. */
enum exo_setup_section { SETUP_INDEX, SETUP_BOOT, SETUP_POWER, SETUP_INTERFACE, SETUP_BEHAVIOR, SETUP_COUNT };
static lv_obj_t *setup_page;
static lv_obj_t *setup_panels[SETUP_COUNT];
static lv_obj_t *setup_context[SETUP_COUNT];
static lv_obj_t *setup_delay;
static lv_obj_t *setup_backlight;

enum setup_kind { SETUP_ACTION, SETUP_BOOL, SETUP_UINT, SETUP_CHOICE };
enum setup_risk { SETUP_NORMAL, SETUP_BOOT_POLICY, SETUP_LIVE };
enum setting_id { SET_AUTOBOOT, SET_DELAY, SET_NOGC, SET_R2P, SET_POWER,
                  SET_BACKLIGHT, SET_THEME, SET_CLOCK, SET_JOYCON_EXPORT, SET_INTERFACE_SAVE,
                  SET_HOME, SET_DENSITY, SET_VERIFY, SET_BEHAVIOR_SAVE, SETTING_COUNT };
typedef struct {
	const char *id, *label, *help;
	unsigned section, row;
	enum setup_kind kind;
	enum setup_risk risk;
	u32 *value;
	unsigned minimum, maximum, step;
	lv_action_t action;
} setup_setting_t;
static lv_obj_t *setup_setting_buttons[SETTING_COUNT];
static const setup_setting_t setup_settings[SETTING_COUNT] = {
#include "registry/setup_settings.inc"
};
_Static_assert((unsigned)SETTING_COUNT==(unsigned)EXUI_SETUP_COUNT,"shared setup descriptor count");

/* Observation stamps only; actual values continue to live in h_cfg/n_cfg and
 * every write invokes the existing native handler below. No mirrored settings
 * owner or extra persistence path is introduced. */
static uint32_t setup_observed[SETTING_COUNT+4];
static uint64_t setup_revision=1;
static bool setup_observed_valid;
static struct {
	unsigned index;
	exui_change request;
	exui_version response;
	bool valid;
} setup_replies[8];
static unsigned setup_reply_next;

static void _setup_observe(void)
{
	uint32_t current[SETTING_COUNT+4];
	for (unsigned i=0;i<SETTING_COUNT;i++) current[i]=setup_settings[i].value?*setup_settings[i].value:0;
	current[SETTING_COUNT]=h_cfg.autoboot_list;
	current[SETTING_COUNT+1]=n_cfg.timeoffset;current[SETTING_COUNT+2]=n_cfg.timedst;
	current[SETTING_COUNT+3]=(ini_changes_made?1u:0u)|(nyx_changes_made?2u:0u);
	if (setup_observed_valid && memcmp(current,setup_observed,sizeof(current)) && setup_revision<UINT64_MAX)
		setup_revision++;
	memcpy(setup_observed,current,sizeof(current));setup_observed_valid=true;
}

static unsigned _setup_index(const char *id)
{
	for (unsigned i=0;i<SETTING_COUNT;i++) if (!strcmp(id,setup_settings[i].id)) return i;
	return SETTING_COUNT;
}

static exui_result _setup_owner_read(void *unused,const exui_feature *feature,
                                    exui_value *value,exui_version *version)
{
	(void)unused;
	const exui_access *access=exo_interface_access();
	if (!access || !feature || !value || !version) return EXUI_UNAVAILABLE;
	unsigned index=_setup_index(feature->id);
	if (index==SETTING_COUNT) return EXUI_NOT_FOUND;
	_setup_observe();memset(value,0,sizeof(*value));value->type=feature->type;
	if (feature->type!=EXUI_ACTION && setup_settings[index].value) value->number=*setup_settings[index].value;
	*version=(exui_version){access->session_epoch,setup_revision};
	return EXUI_OK;
}

static exui_result _setup_owner_change(void *unused,const exui_feature *feature,
                                      const exui_change *change,exui_version *version)
{
	(void)unused;
	const exui_access *access=exo_interface_access();
	if (!access || !feature || !change || !version) return EXUI_UNAVAILABLE;
	unsigned index=_setup_index(feature->id);
	if (index==SETTING_COUNT) return EXUI_NOT_FOUND;
	if (change->expected.epoch!=access->session_epoch) return EXUI_STALE_SESSION;
	for (unsigned i=0;i<8;i++) {
		if (!setup_replies[i].valid || setup_replies[i].request.origin!=change->origin ||
		    setup_replies[i].request.request_id!=change->request_id) continue;
		const exui_change *old=&setup_replies[i].request;
		if (setup_replies[i].index!=index || old->expected.epoch!=change->expected.epoch ||
		    old->expected.revision!=change->expected.revision || old->value.type!=change->value.type ||
		    old->value.number!=change->value.number || strcmp(old->value.text,change->value.text)) return EXUI_CONFLICT;
		*version=setup_replies[i].response;return EXUI_OK;
	}
	_setup_observe();
	if (change->expected.revision!=setup_revision) return EXUI_CONFLICT;
	if (setup_revision==UINT64_MAX) return EXUI_CAPACITY;
	exui_result valid=exui_validate(feature,&change->value);
	if (valid!=EXUI_OK) return valid;
	const setup_setting_t *setting=&setup_settings[index];
	lv_obj_t *widget=index==SET_DELAY?setup_delay:index==SET_BACKLIGHT?setup_backlight:setup_setting_buttons[index];
	if (!widget || !setting->action) return EXUI_UNAVAILABLE;
	if (setting->kind==SETUP_ACTION) {
		/* Common feature permissions require LOCAL for these actions. Native
		 * dialogs/confirmation, export and persistence remain the real owner. */
		(void)setting->action(widget);
	} else if (index==SET_DELAY) {
		lv_ddlist_set_selected(widget,(uint16_t)change->value.number);(void)setting->action(widget);
	} else if (index==SET_BACKLIGHT) {
		lv_bar_set_value(widget,(int16_t)change->value.number);(void)setting->action(widget);
	} else {
		/* Original Boolean/choice actions cycle at most four valid values. */
		for (unsigned attempt=0;attempt<=setting->maximum-setting->minimum &&
		     *setting->value!=(uint32_t)change->value.number;attempt++) (void)setting->action(widget);
	}
	_setup_observe();
	if (setting->kind!=SETUP_ACTION && (!setting->value || *setting->value!=(uint32_t)change->value.number))
		return EXUI_UNSUPPORTED;
	*version=(exui_version){access->session_epoch,setup_revision};
	setup_replies[setup_reply_next].index=index;setup_replies[setup_reply_next].request=*change;
	setup_replies[setup_reply_next].response=*version;setup_replies[setup_reply_next].valid=true;
	setup_reply_next=(setup_reply_next+1)%8;
	return EXUI_OK;
}

/* Persistent setup objects only. No focus-time allocation or stale window
 * pointers; the table is cleared whenever Setup Utility is constructed. */
static struct {
	lv_obj_t *button;
	const setup_setting_t *setting;
} setup_focus_bindings[SETTING_COUNT + 4];
static unsigned setup_focus_count;

static void _setup_describe(const setup_setting_t *setting)
{
	const char *risk = setting->risk == SETUP_LIVE ? "Live preview" :
		setting->risk == SETUP_BOOT_POLICY ? "Boot policy; save to persist" : "Configuration";
	char text[256];
	s_printf(text, "%s | %s\n%s", setting->label, risk, setting->help);
	lv_label_set_text(setup_context[setting->section], text);
}

void exo_setup_focus(lv_obj_t *button)
{
	for (unsigned i = 0; i < setup_focus_count; ++i)
	{
		if (setup_focus_bindings[i].button != button)
			continue;
		_setup_describe(setup_focus_bindings[i].setting);
		return;
	}
}

bool exo_setup_reveal_feature(const char *id)
{
	if (!id || !setup_page) return false;
	unsigned index=_setup_index(id);
	if (index==SETTING_COUNT) return false;
	const setup_setting_t *setting=&setup_settings[index];
	lv_obj_t *control=index==SET_DELAY?setup_delay:index==SET_BACKLIGHT?setup_backlight:setup_setting_buttons[index];
	if (!control || !setup_context[setting->section]) return false;
	for (unsigned i=0;i<SETUP_COUNT;i++) if (!setup_panels[i]) return false;
	for (unsigned i=0;i<SETUP_COUNT;i++) lv_obj_set_hidden(setup_panels[i],i!=setting->section);
	_setup_describe(setting);
	lv_page_focus(setup_page,control,0);
	return true;
}

static lv_res_t _setup_press_help(lv_obj_t *button)
{
	exo_setup_focus(button);
	return LV_RES_OK;
}

static void _setup_bind_focus(lv_obj_t *button, const setup_setting_t *setting)
{
	if (setup_focus_count >= sizeof(setup_focus_bindings) / sizeof(setup_focus_bindings[0]))
		return;
	setup_focus_bindings[setup_focus_count].button = button;
	setup_focus_bindings[setup_focus_count++].setting = setting;
	lv_btn_set_action(button, LV_BTN_ACTION_PR, _setup_press_help);
}

static lv_res_t _setup_open(lv_obj_t *button)
{
	lv_btn_ext_t *ext = lv_obj_get_ext_attr(button);
	unsigned section = ext->idx;
	if (section >= SETUP_COUNT)
		return LV_RES_OK;
	for (unsigned i = 0; i < SETUP_COUNT; ++i)
		lv_obj_set_hidden(setup_panels[i], i != section);
	return LV_RES_OK;
}

static void _setup_route(lv_obj_t *parent, unsigned row, unsigned section,
                         const char *label, const char *help)
{
	lv_obj_t *button = exo_ui_row(parent, 0, row, label, help, _setup_open);
	lv_btn_ext_t *ext = lv_obj_get_ext_attr(button);
	ext->idx = section;
}

static void _setup_tabs_create(lv_obj_t *panel, unsigned current)
{
    static const struct { unsigned section; const char *label; } tabs[] = {
        { SETUP_INDEX, "< Setup" },
        { SETUP_BOOT, "Boot" },
        { SETUP_POWER, "Power" },
        { SETUP_INTERFACE, "Display / Input" },
        { SETUP_BEHAVIOR, "Startup / Data" },
    };
    for (unsigned i = 0; i < sizeof(tabs) / sizeof(tabs[0]); ++i)
    {
        lv_obj_t *button = exo_ui_compact_action(panel,
            EXO_SETUP_TAB_X + i * EXO_SETUP_TAB_STEP, EXO_SETUP_TAB_Y,
            EXO_SETUP_TAB_W, EXO_SETUP_TAB_H, tabs[i].label, _setup_open);
        ((lv_btn_ext_t *)lv_obj_get_ext_attr(button))->idx = tabs[i].section;
        exo_tab_position(button, i, tabs[i].section == current);
    }
}

static lv_obj_t *_setup_panel(lv_obj_t *parent, unsigned section, const char *title)
{
	lv_obj_t *panel = lv_cont_create(parent, NULL);
	lv_cont_set_style(panel, &lv_style_transp);
	lv_cont_set_fit(panel, false, false);
	lv_cont_set_layout(panel, LV_LAYOUT_OFF);
	lv_obj_set_size(panel, 1040, 592);
	lv_obj_set_pos(panel, 0, 0);
	lv_obj_set_click(panel, false);
	setup_panels[section] = panel;
	if (section != SETUP_INDEX)
	{
		_setup_tabs_create(panel, section);
		setup_context[section] = lv_label_create(panel, NULL);
		lv_obj_set_style(setup_context[section], &hint_small_style_white);
		lv_label_set_long_mode(setup_context[section], LV_LABEL_LONG_BREAK);
		lv_obj_set_width(setup_context[section], 970);
		lv_label_set_static_text(setup_context[section], title);
		lv_obj_set_pos(setup_context[section], 24, 500);
	}
	return panel;
}

/* Buttons complement native touch widgets for Joy-Con/remote pointer focus.
 * Read the current widget value so mixed input cannot desynchronise. */
static lv_res_t _setup_delay_down(lv_obj_t *btn)
{
	(void)btn;
	u16 v = lv_ddlist_get_selected(setup_delay);
	if (v > setup_settings[SET_DELAY].minimum)
	{
		lv_ddlist_set_selected(setup_delay, v - setup_settings[SET_DELAY].step);
		_autoboot_delay_action(setup_delay);
	}
	return LV_RES_OK;
}
static lv_res_t _setup_delay_up(lv_obj_t *btn)
{
	(void)btn;
	u16 v = lv_ddlist_get_selected(setup_delay);
	if (v < setup_settings[SET_DELAY].maximum)
	{
		lv_ddlist_set_selected(setup_delay, v + setup_settings[SET_DELAY].step);
		_autoboot_delay_action(setup_delay);
	}
	return LV_RES_OK;
}
static lv_res_t _setup_brightness_down(lv_obj_t *btn)
{
	(void)btn;
	int v = lv_slider_get_value(setup_backlight);
	const setup_setting_t *setting = &setup_settings[SET_BACKLIGHT];
	lv_bar_set_value(setup_backlight, v > (int)(setting->minimum + setting->step) ? v - setting->step : setting->minimum);
	_slider_brightness_action(setup_backlight);
	return LV_RES_OK;
}
static lv_res_t _setup_brightness_up(lv_obj_t *btn)
{
	(void)btn;
	int v = lv_slider_get_value(setup_backlight);
	const setup_setting_t *setting = &setup_settings[SET_BACKLIGHT];
	lv_bar_set_value(setup_backlight, v < (int)(setting->maximum - setting->step) ? v + setting->step : setting->maximum);
	_slider_brightness_action(setup_backlight);
	return LV_RES_OK;
}

/* Keep step controls on the same row as the edited value, rather than
 * making each increment a full-width menu item. */
static void _setup_step(lv_obj_t *panel, int x, int y, const char *label, lv_action_t action,
                        const setup_setting_t *setting)
{
	lv_obj_t *button = exo_ui_compact_action(panel, x, y, 48, 42, label, action);
	_setup_bind_focus(button, setting);
}
static void _setup_help(lv_obj_t *panel, int y, const char *text)
{
	lv_obj_t *label = lv_label_create(panel, NULL);
	lv_obj_set_style(label, &hint_small_style_white);
	lv_label_set_long_mode(label, LV_LABEL_LONG_BREAK);
	lv_obj_set_width(label, 388);
	lv_label_set_static_text(label, text);
	lv_obj_set_pos(label, 610, y);
}

static void _setup_refresh_widgets(void)
{
	for (unsigned i = 0; i < SETTING_COUNT; ++i)
	{
		const setup_setting_t *setting = &setup_settings[i];
		lv_obj_t *button = setup_setting_buttons[i];
		if (!button)
			continue;
		if (setting->kind == SETUP_BOOL || i == SET_AUTOBOOT)
			_setup_bool_label(button, setting->label, *setting->value != 0);
		else if (i == SET_HOME)
			_setup_choice_label(button, setting->label, setup_home_choices[n_cfg.home_screen <= 3 ? n_cfg.home_screen : 0]);
		else if (i == SET_DENSITY)
			_setup_choice_label(button, setting->label, n_cfg.entries_5_col ? "10" : "8");
		else if (i == SET_VERIFY)
			_setup_choice_label(button, setting->label, setup_verify_choices[n_cfg.verification <= 3 ? n_cfg.verification : 1]);
	}
	lv_ddlist_set_selected(setup_delay, h_cfg.bootwait <= 20 ? h_cfg.bootwait : 20);
	lv_bar_set_value(setup_backlight, h_cfg.backlight);
	/* Restore the hardware preview as well as its configuration value. */
	display_backlight_brightness(lv_slider_get_value(setup_backlight) - 20, 0);
}

void exo_setup_discard_changes(void)
{
	if (!setup_saved_valid)
		return;
	h_cfg.autoboot = setup_saved.autoboot;
	h_cfg.autoboot_list = setup_saved.autoboot_list;
	h_cfg.bootwait = setup_saved.bootwait;
	h_cfg.backlight = setup_saved.backlight;
	h_cfg.autohosoff = setup_saved.autohosoff;
	h_cfg.autonogc = setup_saved.autonogc;
	h_cfg.updater2p = setup_saved.updater2p;
	ini_changes_made = false;
	if (interface_saved_valid)
	{
		n_cfg.home_screen = interface_saved.home_screen;
		n_cfg.entries_5_col = interface_saved.entries_5_col;
		n_cfg.verification = interface_saved.verification;
		n_cfg.timeoffset = interface_saved.timeoffset;
		n_cfg.timedst = interface_saved.timedst;
		max77620_rtc_set_epoch_offset(n_cfg.timeoffset == 1 ? 0 : (int)n_cfg.timeoffset);
		max77620_rtc_set_auto_dst(n_cfg.timedst);
		nyx_changes_made = false;
	}
	_setup_refresh_widgets();
}

static void _setup_restore_defaults(void)
{
	/* Match config.c defaults for the fields exposed by this UI only.
	 * Do not call set_default_configuration(): it resets hardware state. */
	h_cfg.autoboot = 0;
	h_cfg.autoboot_list = 0;
	h_cfg.bootwait = 3;
	h_cfg.backlight = 100;
	h_cfg.autohosoff = h_cfg.t210b01 ? 1 : 0;
	h_cfg.autonogc = 1;
	h_cfg.updater2p = 0;
	ini_changes_made = true;
	/* Keep the user's clock and theme, and unrelated hardware preferences. */
	n_cfg.home_screen = 0;
	n_cfg.entries_5_col = 0;
	n_cfg.verification = 1;
	nyx_changes_made = true;
	_setup_refresh_widgets();
}

static lv_res_t _setup_confirm_changes(lv_obj_t *btns, const char *txt)
{
	int choice = lv_btnm_get_pressed(btns);
	lv_obj_t *mbox = lv_mbox_get_from_btn(btns);
	bool defaults = lv_obj_get_free_num(mbox) != 0;
	nyx_mbox_action(btns, txt);
	if (!choice)
	{
		if (defaults)
			_setup_restore_defaults();
		else
			exo_setup_discard_changes();
	}
	return LV_RES_INV;
}

static lv_res_t _setup_confirm(lv_obj_t *button)
{
	bool defaults = lv_obj_get_free_num(button) != 0;
	lv_obj_t *mbox = exo_modal_create(650);
	lv_obj_set_free_num(mbox, defaults);
	lv_mbox_set_text(mbox, defaults ?
		"Load boot, power, backlight, startup and verification defaults? Clock and theme are retained. Save Options applies changes." :
		"Discard all pending boot and interface changes?");
	static const char *map[] = { "Confirm", "Cancel", "" };
	lv_mbox_add_btns(mbox, map, _setup_confirm_changes);
	exo_modal_present(mbox);
	return LV_RES_OK;
}

static lv_obj_t *_setup_render_setting(const setup_setting_t *setting)
{
	lv_obj_t *panel = setup_panels[setting->section];
	lv_obj_t *button = exo_ui_row(panel, setting->row / 4, setting->row % 4,
		setting->label, setting->help, setting->action);
	_setup_bind_focus(button, setting);
	if (setting->kind == SETUP_BOOL)
		_setup_attach_toggle(button);
	if (setting->kind == SETUP_CHOICE)
		_setup_attach_choice(button);
	if (setting->kind == SETUP_BOOL || setting == &setup_settings[SET_AUTOBOOT])
		_setup_bool_label(button, setting->label, *setting->value != 0);
	else if (setting == &setup_settings[SET_HOME])
		_setup_choice_label(button, setting->label, setup_home_choices[n_cfg.home_screen <= 3 ? n_cfg.home_screen : 0]);
	else if (setting == &setup_settings[SET_DENSITY])
		_setup_choice_label(button, setting->label, n_cfg.entries_5_col ? "10" : "8");
	else if (setting == &setup_settings[SET_VERIFY])
		_setup_choice_label(button, setting->label, setup_verify_choices[n_cfg.verification <= 3 ? n_cfg.verification : 1]);
	return button;
}

void create_tab_options(lv_theme_t *th, lv_obj_t *parent)
{
	(void)th;
	setup_page=parent;
	setup_focus_count = 0;
	setup_toggle_count = 0;
	setup_choice_count = 0;
	memset(setup_choices, 0, sizeof(setup_choices));
	memset(setup_toggles, 0, sizeof(setup_toggles));
	memset(setup_setting_buttons, 0, sizeof(setup_setting_buttons));
	nyx_options_clear_ini_changes_made();
	_interface_capture_saved();
	exo_ui_page(parent, "Setup Utility", "Select a section. Save Options persists boot and interface changes.");
	static const struct {
		unsigned id;
		const char *label, *description;
	} sections[] = {
		{ SETUP_BOOT, "Boot Configuration", "Default entry, boot delay, NoGC and reboot payload." },
		{ SETUP_POWER, "Power Configuration", "HOS shutdown wakeup policy." },
		{ SETUP_INTERFACE, "Display / Input", "Backlight, theme, clock and Joy-Con." },
		{ SETUP_BEHAVIOR, "Startup / Data", "Startup screen, boot list density and backup verification." },
	};
	lv_obj_t *index = _setup_panel(parent, SETUP_INDEX, NULL);
	for (unsigned i = 0; i < sizeof(sections) / sizeof(sections[0]); ++i)
	{
		_setup_route(index, i, sections[i].id, sections[i].label, sections[i].description);
		_setup_panel(parent, sections[i].id, sections[i].label);
	}
	lv_obj_t *discard = exo_ui_row(index, 1, 0, "Discard Changes",
		EXO_HELP_CONFIG "Revert unsaved boot/interface edits.", _setup_confirm);
	lv_obj_set_free_num(discard, 0);
	lv_obj_t *defaults = exo_ui_row(index, 1, 1, "Load Defaults",
		EXO_HELP_CONFIG "Stage defaults; keep theme and clock.", _setup_confirm);
	lv_obj_set_free_num(defaults, 1);
	for (unsigned i = 0; i < SETTING_COUNT; ++i)
	{
		const setup_setting_t *setting = &setup_settings[i];
		if (setting->kind != SETUP_UINT)
		{
			lv_obj_t *button = _setup_render_setting(setting);
			setup_setting_buttons[i] = button;
			if (i == SET_AUTOBOOT)
				autoboot_btn = button;
			continue;
		}
		lv_obj_t *panel = setup_panels[setting->section];
		int y = 88 + setting->row * 62;
		lv_obj_t *label = lv_label_create(panel, NULL);
		lv_label_set_static_text(label, setting->label);
		lv_obj_set_pos(label, 36, y + 14);
		if (i == SET_DELAY)
		{
			setup_delay = lv_ddlist_create(panel, NULL);
			exo_select_style(setup_delay);
			lv_ddlist_set_draw_arrow(setup_delay, true);
			lv_ddlist_set_options(setup_delay,
				"No bootlogo\n1 second\n2 seconds\n3 seconds\n4 seconds\n5 seconds\n6 seconds"
				"\n7 seconds\n8 seconds\n9 seconds\n10 seconds\n11 seconds\n12 seconds"
				"\n13 seconds\n14 seconds\n15 seconds\n16 seconds\n17 seconds\n18 seconds"
				"\n19 seconds\n20 seconds");
			lv_ddlist_set_selected(setup_delay, *setting->value <= setting->maximum ? *setting->value : setting->maximum);
			lv_obj_set_width(setup_delay, 198);
			lv_ddlist_set_fix_height(setup_delay, 250);
			lv_obj_set_pos(setup_delay, 270, y + 3);
			lv_ddlist_set_action(setup_delay, setting->action);
			_setup_step(panel, 480, y + 6, "-", _setup_delay_down, setting);
			_setup_step(panel, 536, y + 6, "+", _setup_delay_up, setting);
		}
		else
		{
			setup_backlight = lv_slider_create(panel, NULL);
			exo_slider_style(setup_backlight);
			lv_obj_set_width(setup_backlight, 198);
			lv_bar_set_range(setup_backlight, setting->minimum, setting->maximum);
			lv_bar_set_value(setup_backlight, *setting->value);
			lv_slider_set_action(setup_backlight, setting->action);
			lv_obj_set_pos(setup_backlight, 270, y + 14);
			_setup_step(panel, 480, y + 5, "-", _setup_brightness_down, setting);
			_setup_step(panel, 536, y + 5, "+", _setup_brightness_up, setting);
		}
		_setup_help(panel, y + 6, setting->help);
	}
	lv_obj_set_top(setup_delay, true);
	for (unsigned i = 0; i < SETUP_COUNT; ++i)
		lv_obj_set_hidden(setup_panels[i], i != SETUP_INDEX);
	if (exo_interface_ready()) {
		exui_provider provider={"exoboot.setup",NULL,_setup_owner_read,_setup_owner_change};
		(void)exui_bind(exo_interface_registry(),&provider);
		_setup_observe();
	}
}

lv_res_t exo_theme_editor_open(lv_obj_t *button)
{
	return _create_window_nyx_colors(button);
}
