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
#include "widgets/progress.h"
#include "gui_emmc_tools.h"
#include "gui_tools.h"
#include "fe_emmc_tools.h"
#include "../config.h"
#include "../hos/pkg1.h"
#include "../hos/pkg2.h"
#include "../hos/hos.h"
#include <libs/fatfs/ff.h>

extern char *emmcsn_path_impl(char *path, char *sub_dir, char *filename, sdmmc_storage_t *storage);

typedef struct _emmc_backup_buttons_t
{
	lv_obj_t *emmc_boot;
	lv_obj_t *emmc_raw_gpp;
	lv_obj_t *emmc_sys;
	lv_obj_t *emmc_usr;
	bool raw_emummc;
	bool restore;
} emmc_backup_buttons_t;

static emmc_backup_buttons_t emmc_btn_ctxt;

static void _create_window_backup_restore(emmcPartType_t type, const char* win_label)
{
	emmc_tool_gui_t emmc_tool_gui_ctxt = {0};

	emmc_tool_gui_ctxt.raw_emummc = emmc_btn_ctxt.raw_emummc;

	char win_label_full[80];

	s_printf(win_label_full, "%s%s", emmc_btn_ctxt.restore ? SYMBOL_DOWNLOAD"  Restore " : SYMBOL_UPLOAD"  Backup ", win_label+3);

	lv_obj_t *win = exo_operation_begin(win_label_full, NULL, &emmc_tool_gui_ctxt);

	static lv_style_t bar_teal_bg, bar_teal_ind, bar_orange_bg, bar_orange_ind, bar_white_ind;

	exo_progress_palette(&bar_teal_bg, lv_theme_get_current()->bar.bg, 0x005a47);

	exo_progress_palette(&bar_teal_ind, lv_theme_get_current()->bar.indic, 0x00FFC9);

	exo_progress_palette(&bar_orange_bg, lv_theme_get_current()->bar.bg, 0x755000);

	exo_progress_palette(&bar_orange_ind, lv_theme_get_current()->bar.indic, 0xFFAE00);

	exo_progress_palette(&bar_white_ind, lv_theme_get_current()->bar.indic, 0xF0F0F0);

	emmc_tool_gui_ctxt.bar_teal_bg = &bar_teal_bg;
	emmc_tool_gui_ctxt.bar_teal_ind = &bar_teal_ind;
	emmc_tool_gui_ctxt.bar_orange_bg = &bar_orange_bg;
	emmc_tool_gui_ctxt.bar_orange_ind = &bar_orange_ind;
	emmc_tool_gui_ctxt.bar_white_bg = exo_progress_track();
	emmc_tool_gui_ctxt.bar_white_ind = &bar_white_ind;

	if (!emmc_btn_ctxt.restore)
		dump_emmc_selected(type, &emmc_tool_gui_ctxt);
	else
		restore_emmc_selected(type, &emmc_tool_gui_ctxt);

	exo_operation_end(win, &emmc_tool_gui_ctxt);

	// Refresh AutoRCM button.
	if (emmc_btn_ctxt.restore && (type == PART_BOOT) && !emmc_btn_ctxt.raw_emummc)
	{
		if (get_set_autorcm_status(false))
			lv_btn_set_state(autorcm_btn, LV_BTN_STATE_TGL_REL);
		else
			lv_btn_set_state(autorcm_btn, LV_BTN_STATE_REL);
		nyx_generic_onoff_toggle(autorcm_btn);

		if (h_cfg.rcm_patched)
		{
			lv_obj_set_click(autorcm_btn, false);
			lv_btn_set_state(autorcm_btn, LV_BTN_STATE_INA);
		}
	}
}

/* Explicit action identity: labels may change with the selected storage,
 * but the native backup/restore backend receives the same partition enum. */
static lv_res_t _emmc_backup_buttons_decider(lv_obj_t *btn)
{
	if (!nyx_emmc_check_battery_enough())
		return LV_RES_OK;
	const char *boot = emmc_btn_ctxt.raw_emummc ? SYMBOL_UPLOAD"  SD emuMMC BOOT0 & BOOT1" : SYMBOL_UPLOAD"  eMMC BOOT0 & BOOT1";
	const char *raw = emmc_btn_ctxt.raw_emummc ? SYMBOL_UPLOAD"  SD emuMMC RAW GPP" : SYMBOL_UPLOAD"  eMMC RAW GPP";
	if (emmc_btn_ctxt.emmc_boot == btn)
		_create_window_backup_restore(PART_BOOT, boot);
	else if (emmc_btn_ctxt.emmc_raw_gpp == btn)
		_create_window_backup_restore(PART_RAW, raw);
	else if (!emmc_btn_ctxt.raw_emummc && emmc_btn_ctxt.emmc_sys == btn)
		_create_window_backup_restore(emmc_btn_ctxt.restore ? PART_GP_ALL : PART_SYSTEM,
			emmc_btn_ctxt.restore ? SYMBOL_UPLOAD"  eMMC ALL" : SYMBOL_UPLOAD"  eMMC SYS");
	else if (!emmc_btn_ctxt.raw_emummc && !emmc_btn_ctxt.restore && emmc_btn_ctxt.emmc_usr == btn)
		_create_window_backup_restore(PART_USER, SYMBOL_UPLOAD"  eMMC USER");
	return LV_RES_OK;
}

static void _emmc_target_enabled(lv_obj_t *btn, bool enabled)
{
	if (!btn)
		return;
	lv_obj_set_click(btn, enabled);
	lv_btn_set_state(btn, enabled ? LV_BTN_STATE_REL : LV_BTN_STATE_INA);
}

static void _emmc_update_target(lv_obj_t *btn)
{
	bool raw = emmc_btn_ctxt.raw_emummc;
	lv_label_set_text(lv_obj_get_child(btn, NULL), raw ?
		"Target: SD raw emuMMC" : "Target: internal eMMC");
	lv_label_set_text(lv_obj_get_child(emmc_btn_ctxt.emmc_boot, NULL), raw ?
		"emuMMC BOOT0 & BOOT1" : "eMMC BOOT0 & BOOT1");
	lv_label_set_text(lv_obj_get_child(emmc_btn_ctxt.emmc_raw_gpp, NULL), raw ?
		"emuMMC RAW GPP" : "eMMC RAW GPP");
	_emmc_target_enabled(emmc_btn_ctxt.emmc_sys, !raw);
	_emmc_target_enabled(emmc_btn_ctxt.emmc_usr, !raw);
}

static lv_res_t _emmc_backup_buttons_raw_toggle(lv_obj_t *btn)
{
	emmc_btn_ctxt.raw_emummc = !emmc_btn_ctxt.raw_emummc;
	_emmc_update_target(btn);
	return LV_RES_OK;
}

static lv_res_t _open_backup_restore(bool restore)
{
	emmc_btn_ctxt.restore = restore;
	emmc_btn_ctxt.raw_emummc = false;
	emmc_btn_ctxt.emmc_usr = NULL;
	lv_obj_t *win = exo_create_detail_window(restore ? "Storage / Restore" : "Storage / Backup", NULL);
	lv_obj_t *content = lv_win_get_content(win);
	lv_win_set_layout(win, LV_LAYOUT_OFF);
	lv_page_set_scrl_fit(content, false, false);
	lv_page_set_scrl_height(content, 572);
	lv_obj_t *heading = lv_label_create(content, NULL);
	lv_obj_set_style(heading, &hint_small_style_white);
	lv_label_set_long_mode(heading, LV_LABEL_LONG_BREAK);
	lv_obj_set_width(heading, 940);
	lv_label_set_static_text(heading, restore ?
		"RESTORE overwrites the selected target. Verify the source and confirm on the device." :
		"BACKUP reads the selected source. Make sure the SD card has sufficient free space.");
	lv_obj_set_pos(heading, 24, 4);
	lv_obj_t *target = exo_ui_window_row(content, 0, "Target: internal eMMC",
		EXO_HELP_MENU "Select internal or emulated storage.", _emmc_backup_buttons_raw_toggle);
	emmc_btn_ctxt.emmc_boot = exo_ui_window_row(content, 1, "eMMC BOOT0 & BOOT1",
		restore ? EXO_HELP_OVERWRITE "Replace selected boot partitions." :
		EXO_HELP_EXPORT "Copy boot partitions; pair with GPP.", _emmc_backup_buttons_decider);
	emmc_btn_ctxt.emmc_raw_gpp = exo_ui_window_row(content, 2, "eMMC RAW GPP",
		restore ? EXO_HELP_OVERWRITE "Replace system and user area." :
		EXO_HELP_EXPORT "Copy full system and user area.", _emmc_backup_buttons_decider);
	emmc_btn_ctxt.emmc_sys = exo_ui_window_row(content, 3, restore ? "eMMC ALL" : "eMMC SYS",
		restore ? EXO_HELP_OVERWRITE "Replace all internal GPP partitions." :
		EXO_HELP_EXPORT "Internal system partitions, no USER.", _emmc_backup_buttons_decider);
	if (!restore)
		emmc_btn_ctxt.emmc_usr = exo_ui_window_row(content, 4, "eMMC USER",
		EXO_HELP_EXPORT "User partition only; not full NAND.", _emmc_backup_buttons_decider);
	_emmc_update_target(target);
	return LV_RES_OK;
}

lv_res_t create_window_backup_tool(lv_obj_t *btn)
{
	(void)btn;
	return _open_backup_restore(false);
}

lv_res_t create_window_restore_tool(lv_obj_t *btn)
{
	(void)btn;
	return _open_backup_restore(true);
}
