/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <libs/fatfs/ff.h>
#include <storage/config_commit.h>

/* Mock three directory entries. Values represent complete generations.
 * Faults occur before a directory operation; torn FAT sectors are out of scope. */
static int entries[3], fail_at, op_count, fail_rollback, stat_error;
static int slot(const char *p)
{
	if (!strcmp(p, EXO_MAIN_INI)) return 0;
	if (!strcmp(p, EXO_MAIN_TMP)) return 1;
	assert(!strcmp(p, EXO_MAIN_BAK));
	return 2;
}
FRESULT f_stat(const TCHAR *path, FILINFO *info)
{
	(void)info;
	if (stat_error && slot(path) == 0) return FR_DISK_ERR;
	return entries[slot(path)] ? FR_OK : FR_NO_FILE;
}
FRESULT f_unlink(const TCHAR *path)
{
	int i = slot(path);
	if (++op_count == fail_at) return FR_DISK_ERR;
	if (!entries[i]) return FR_NO_FILE;
	entries[i] = 0;
	return FR_OK;
}
FRESULT f_rename(const TCHAR *from, const TCHAR *to)
{
	int a = slot(from), b = slot(to);
	if (++op_count == fail_at || (fail_rollback && a == 2 && b == 0))
		return FR_DISK_ERR;
	if (!entries[a]) return FR_NO_FILE;
	if (entries[b]) return FR_EXIST;
	entries[b] = entries[a];
	entries[a] = 0;
	return FR_OK;
}
static void reset(int main, int stage, int backup)
{
	entries[0] = main; entries[1] = stage; entries[2] = backup;
	fail_at = op_count = fail_rollback = stat_error = 0;
}
static int current(void)
{
	return entries[slot(exo_config_read_path(EXO_MAIN_INI, EXO_MAIN_BAK))];
}
int main(void)
{
	reset(1, 2, 3);
	assert(!exo_config_commit(EXO_MAIN_INI, EXO_MAIN_TMP, EXO_MAIN_BAK));
	assert(current() == 2 && entries[2] == 1);
	for (int fault = 1; fault <= 3; ++fault)
	{
		reset(1, 2, 3); fail_at = fault;
		assert(exo_config_commit(EXO_MAIN_INI, EXO_MAIN_TMP, EXO_MAIN_BAK));
		assert(current() == 1);
	}
	reset(1, 2, 3); fail_at = 3; fail_rollback = 1;
	assert(exo_config_commit(EXO_MAIN_INI, EXO_MAIN_TMP, EXO_MAIN_BAK));
	assert(!entries[0] && current() == 1);
	fail_rollback = 0;
	assert(!exo_config_recover(EXO_MAIN_INI, EXO_MAIN_BAK));
	assert(entries[0] == 1);
	reset(0, 2, 1); /* power loss between renames */
	assert(current() == 1);
	assert(exo_config_commit(EXO_MAIN_INI, EXO_MAIN_TMP, EXO_MAIN_BAK));
	assert(!exo_config_recover(EXO_MAIN_INI, EXO_MAIN_BAK));
	assert(!exo_config_commit(EXO_MAIN_INI, EXO_MAIN_TMP, EXO_MAIN_BAK));
	assert(current() == 2 && entries[2] == 1);
	reset(0, 2, 0); /* first save */
	assert(!current()); /* incomplete staging file never read */
	assert(!exo_config_recover(EXO_MAIN_INI, EXO_MAIN_BAK));
	assert(!exo_config_commit(EXO_MAIN_INI, EXO_MAIN_TMP, EXO_MAIN_BAK));
	assert(current() == 2);
	reset(1, 2, 3); stat_error = 1;
	assert(exo_config_recover(EXO_MAIN_INI, EXO_MAIN_BAK));
	assert(exo_config_commit(EXO_MAIN_INI, EXO_MAIN_TMP, EXO_MAIN_BAK));
	assert(op_count == 0 && entries[0] == 1 && entries[2] == 3);
	puts("config commit fault matrix PASS");
	return 0;
}
