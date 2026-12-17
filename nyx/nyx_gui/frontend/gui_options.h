/*
 * Copyright (c) 2018-2019 CTCaer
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

#ifndef _GUI_OPTIONS_H_
#define _GUI_OPTIONS_H_

#include <libs/lvgl/lvgl.h>

void exo_setup_focus(lv_obj_t *button);
/* Presentation only: reveal the original control without invoking its action. */
bool exo_setup_reveal_feature(const char *id);
/* Explicit route activation reuses the existing local editor/owner lease. */
lv_res_t exo_theme_editor_open(lv_obj_t *button);
void exo_theme_editor_cleanup(lv_obj_t *window);
bool exo_interface_dirty(void);
int exo_interface_save(void);
void exo_setup_discard_changes(void);
void nyx_options_clear_ini_changes_made();
bool nyx_options_get_ini_changes_made();
void first_time_clock_edit(void *param);
void create_tab_options(lv_theme_t *th, lv_obj_t *parent);

#endif
