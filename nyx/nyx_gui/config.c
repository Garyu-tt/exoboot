/*
 * Copyright (c) 2018-2025 CTCaer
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

#include <string.h>
#include <stdlib.h>

#include <bdk.h>
#include <exo_ui_theme.h>

#include "config.h"
#include "interface_owner.h"
#include <libs/fatfs/ff.h>
#include <storage/config_commit.h>

void set_default_configuration()
{
	h_cfg.t210b01 = hw_get_chip_id() == GP_HIDREV_MAJOR_T210B01;
	h_cfg.devmode = fuse_read_hw_state();

	h_cfg.autoboot      = 0;
	h_cfg.autoboot_list = 0;
	h_cfg.bootwait      = 3;
	h_cfg.noticker      = 0; //! TODO: Add GUI option.
	h_cfg.backlight     = 100;
	h_cfg.autohosoff    = h_cfg.t210b01 ? 1 : 0;
	h_cfg.autonogc      = 1;
	h_cfg.updater2p     = 0;
	h_cfg.bootprotect   = 0;

	h_cfg.errors = 0;
	h_cfg.eks = NULL;
	h_cfg.rcm_patched = fuse_check_patched_rcm();
	h_cfg.autorcm_enabled = false;
	h_cfg.emummc_force_disable = false;

	sd_power_cycle_time_start = 0;
}

void set_nyx_default_configuration()
{
	exo_interface_config_reset();
	n_cfg.theme_bg       = EXO_THEME_LEGACY_BG;
	n_cfg.theme_color    = EXO_THEME_LEGACY_HUE;
	n_cfg.entries_5_col  = 0;
	n_cfg.timeoffset     = 0;
	n_cfg.timedst        = 1;
	n_cfg.home_screen    = 0;
	n_cfg.verification   = 1;
	n_cfg.ums_emmc_rw    = 0;
	n_cfg.jc_disable     = 0;
	n_cfg.jc_force_right = 0;
	n_cfg.bpmp_clock     = 0;
}

int create_config_entry()
{
	char lbuf[64];
	FIL fp;
	bool ini_found = false;
	bool puts_failed = false;

	LIST_INIT(ini_sections);

	if (exo_config_recover(EXO_MAIN_INI, EXO_MAIN_BAK))
		return 1;
	if (!ini_parse(&ini_sections, EXO_MAIN_INI, false))
		ini_found = true;
	else
	{
		u8 res = f_open(&fp, EXO_MAIN_INI, FA_READ);
		if (res == FR_NO_FILE || res == FR_NO_PATH)
		{
			f_mkdir("bootloader");
			f_mkdir("bootloader/ini");
			f_mkdir("bootloader/payloads");
			f_mkdir("bootloader/sys");
		}
		else
		{
			if (!res)
				f_close(&fp);
			return 1;
		}
	}

	if (f_open(&fp, EXO_MAIN_TMP, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
	{
		ini_free(&ini_sections);
		return 1;
	}

	// Add config entry.
	puts_failed |= f_puts("[config]\nautoboot=", &fp) < 0;
	itoa(h_cfg.autoboot, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\nautoboot_list=", &fp) < 0;
	itoa(h_cfg.autoboot_list, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;
	/*
	 * Clamp value to default if it exceeds 20s to protect against corruption.
	 * Allow up to 20s though for use in cases where user needs lots of time.
	 * For example dock-only use and r2p with enough time to reach dock and cancel it.
	*/
	u32 bootwait = h_cfg.bootwait > 20 ? 3 : h_cfg.bootwait;
	puts_failed |= f_puts("\nbootwait=", &fp) < 0;
	itoa(bootwait, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\nbacklight=", &fp) < 0;
	itoa(h_cfg.backlight, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\nnoticker=", &fp) < 0;
	itoa(h_cfg.noticker, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\nautohosoff=", &fp) < 0;
	itoa(h_cfg.autohosoff, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\nautonogc=", &fp) < 0;
	itoa(h_cfg.autonogc, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\nupdater2p=", &fp) < 0;
	itoa(h_cfg.updater2p, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\nbootprotect=", &fp) < 0;
	itoa(h_cfg.bootprotect, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\n", &fp) < 0;

	if (ini_found)
	{
		// Re-construct existing entries.
		LIST_FOREACH_ENTRY(ini_sec_t, ini_sec, &ini_sections, link)
		{
			if (!strcmp(ini_sec->name, "config"))
				continue;

			switch (ini_sec->type)
			{
			case INI_CHOICE: // Re-construct Boot entry [ ].
				puts_failed |= f_puts("[", &fp) < 0;
				puts_failed |= f_puts(ini_sec->name, &fp) < 0;
				puts_failed |= f_puts("]\n", &fp) < 0;
				// Re-construct boot entry's config.
				LIST_FOREACH_ENTRY(ini_kv_t, kv, &ini_sec->kvs, link)
				{
					puts_failed |= f_puts(kv->key, &fp) < 0;
					puts_failed |= f_puts("=", &fp) < 0;
					puts_failed |= f_puts(kv->val, &fp) < 0;
					puts_failed |= f_puts("\n", &fp) < 0;
				}
				break;
			case INI_CAPTION: // Re-construct caption entry { }.
				puts_failed |= f_puts("{", &fp) < 0;
				puts_failed |= f_puts(ini_sec->name, &fp) < 0;
				puts_failed |= f_puts("}\n", &fp) < 0;
				break;
			case INI_NEWLINE: // Re-construct cosmetic newline \n.
				puts_failed |= f_puts("\n", &fp) < 0;
				break;
			case INI_COMMENT: // Re-construct comment entry #.
				puts_failed |= f_puts("#", &fp) < 0;
				puts_failed |= f_puts(ini_sec->name, &fp) < 0;
				puts_failed |= f_puts("\n", &fp) < 0;
				break;
			}
		}

		ini_free(&ini_sections);
	}

	int write_failed = f_error(&fp);
	int sync_failed = f_sync(&fp);
	int close_failed = f_close(&fp);
	if (puts_failed || write_failed || sync_failed || close_failed)
		return 1;
	if (exo_config_commit(EXO_MAIN_INI, EXO_MAIN_TMP, EXO_MAIN_BAK))
		return 1;
	h_cfg.bootwait = bootwait;
	return 0;
}

int create_nyx_config_entry(bool force_unmount)
{
	bool sd_mounted = sd_get_card_mounted();

	if (sd_mount())
		return 1;

	char lbuf[64];
	FIL fp;
	bool puts_failed = false;

	// Make sure that bootloader folder exists.
	f_mkdir("bootloader");

	if (exo_config_recover(EXO_NYX_INI, EXO_NYX_BAK) ||
	    f_open(&fp, EXO_NYX_TMP, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
	{
		if (force_unmount || !sd_mounted)
			sd_unmount();
		return 1;
	}

	// Add config entry.
	puts_failed |= f_puts("[config]\nthemebg=", &fp) < 0;
	itoa(n_cfg.theme_bg, lbuf, 16);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\nthemecolor=", &fp) < 0;
	itoa(n_cfg.theme_color, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\nentries5col=", &fp) < 0;
	itoa(n_cfg.entries_5_col, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\ntimeoffset=", &fp) < 0;
	itoa(n_cfg.timeoffset, lbuf, 16);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\ntimedst=", &fp) < 0;
	itoa(n_cfg.timedst, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\nhomescreen=", &fp) < 0;
	itoa(n_cfg.home_screen, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\nverification=", &fp) < 0;
	itoa(n_cfg.verification, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\numsemmcrw=", &fp) < 0;
	itoa(n_cfg.ums_emmc_rw, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\njcdisable=", &fp) < 0;
	itoa(n_cfg.jc_disable, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\njcforceright=", &fp) < 0;
	itoa(n_cfg.jc_force_right, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= f_puts("\nbpmpclock=", &fp) < 0;
	itoa(n_cfg.bpmp_clock, lbuf, 10);
	puts_failed |= f_puts(lbuf, &fp) < 0;

	puts_failed |= exo_interface_config_write(&fp);
	puts_failed |= f_puts("\n", &fp) < 0;

	int write_failed = f_error(&fp);
	int sync_failed = f_sync(&fp);
	int close_failed = f_close(&fp);
	int failed = puts_failed || write_failed || sync_failed || close_failed;
	if (!failed)
		failed = exo_config_commit(EXO_NYX_INI, EXO_NYX_TMP, EXO_NYX_BAK);

	if (force_unmount || !sd_mounted)
		sd_unmount();

	return failed;
}
