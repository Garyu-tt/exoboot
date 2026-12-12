/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_CONFIG_COMMIT_H
#define EXO_CONFIG_COMMIT_H
#include <libs/fatfs/ff.h>

#define EXO_MAIN_INI "bootloader/hekate_ipl.ini"
#define EXO_MAIN_TMP "bootloader/hekate_ipl.tmp"
#define EXO_MAIN_BAK "bootloader/hekate_ipl.bak"
#define EXO_NYX_INI  "bootloader/nyx.ini"
#define EXO_NYX_TMP  "bootloader/nyx.tmp"
#define EXO_NYX_BAK  "bootloader/nyx.bak"

static inline int exo_config_missing(FRESULT res)
{
	return res == FR_NO_FILE || res == FR_NO_PATH;
}

/* Readers never choose an incomplete staging file. A backup is used only
 * when the canonical file is absent, not when the medium reports I/O errors. */
static inline const char *exo_config_read_path(const char *path, const char *backup)
{
	if (exo_config_missing(f_stat(path, NULL)) && f_stat(backup, NULL) == FR_OK)
		return backup;
	return path;
}

/* Recover a commit interrupted between the two renames before starting
 * another transaction. Do not overwrite a backup on an ambiguous error. */
static inline int exo_config_recover(const char *path, const char *backup)
{
	FRESULT result = f_stat(path, NULL);
	if (result == FR_OK)
		return 0;
	if (!exo_config_missing(result))
		return 1;
	result = f_stat(backup, NULL);
	if (exo_config_missing(result))
		return 0;
	if (result != FR_OK)
		return 1;
	return f_rename(backup, path) != FR_OK;
}

/* The caller must have successfully flushed and closed the staging file.
 * Keep the last committed generation after success. FAT directory updates
 * are not atomic; this protects the ordinary interrupted-rename states. */
static inline int exo_config_commit(const char *path, const char *stage, const char *backup)
{
	FRESULT result = f_stat(path, NULL);
	if (result == FR_OK)
	{
		result = f_unlink(backup);
		if (result != FR_OK && !exo_config_missing(result))
			return 1;
		if (f_rename(path, backup) != FR_OK)
			return 1;
		if (f_rename(stage, path) != FR_OK)
		{
			/* If rollback fails, the reader can still select backup. */
			(void)f_rename(backup, path);
			return 1;
		}
		return 0;
	}
	if (!exo_config_missing(result))
		return 1;
	/* First save only: recovery must run before creating the stage. */
	if (!exo_config_missing(f_stat(backup, NULL)))
		return 1;
	return f_rename(stage, path) != FR_OK;
}
#endif
