/*
 * Copyright (c) 2018 naehrwert
 * Copyright (c) 2018-2023 CTCaer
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

#ifndef SD_H
#define SD_H

#include <storage/sdmmc.h>
#include <storage/sd_identity.h>
#include <storage/sdmmc_driver.h>
#include <libs/fatfs/ff.h>

#define SD_BLOCKSIZE SDMMC_DAT_BLOCKSIZE

enum
{
	SD_INIT_FAIL  = 0,
	SD_1BIT_HS25  = 1,
	SD_4BIT_HS25  = 2,
	SD_UHS_SDR82  = 3,
	SD_UHS_SDR104 = 4,
#ifdef BDK_SDMMC_UHS_DDR200_SUPPORT
    SD_UHS_DDR208 = 5
#endif

};

enum
{
	SD_ERROR_INIT_FAIL = 0,
	SD_ERROR_RW_FAIL   = 1,
	SD_ERROR_RW_RETRY  = 2
};

extern sdmmc_t sd_sdmmc;
extern sdmmc_storage_t sd_storage;
extern FATFS sd_fs;

void sd_error_count_increment(u8 type);
u16 *sd_get_error_count();
bool sd_get_card_removed();
bool sd_get_card_initialized();
bool sd_get_card_mounted();
u32  sd_get_mode();
int  sd_init_retry(bool power_cycle);
int  sd_initialize(bool power_cycle);
int  sd_mount();
void sd_unmount();
int sd_identity_snapshot(struct sd_identity *out);
int sd_identity_matches(const struct sd_identity *id);
void sd_identity_invalidate(void);
int sd_guard_active(void);
#if !FF_FS_READONLY && !FF_FS_REENTRANT
int sd_unmount_checked(void); // 0 success; exclusive ownership and closed handles required.
#if defined(FF_SD_MOUNT_FENCE) && FF_SD_MOUNT_FENCE
/* Cooperative local FAT transaction. Caller supplies exclusive serialized
 * execution and retired prior I/O; no production client enabled yet.
 * Begin: 1 acquired, 0 unavailable/busy, -1 quarantined.
 * End: 1 clean retirement, 0 refusal/fault. No automatic recovery. */
struct sd_fat_ticket { uint64_t generation; };
int sd_fat_begin(struct sd_fat_ticket *out);
int sd_fat_current(const struct sd_fat_ticket *ticket);
int sd_fat_end(const struct sd_fat_ticket *ticket);
#ifdef EXO_LD16_SD_INPUTS
int sd_ld16_readonly_begin(void);
int sd_ld16_readonly_active(void);
int sd_ld16_readonly_end(void);
#endif
#endif
#endif
void sd_end();
int  sd_end_checked(void);
bool sd_is_quiesced(void);
#ifdef EXO_LD16_SD_TRIAL
bool sd_ld16_controller_ready(void);
#endif
bool sd_is_gpt();
void *sd_file_read(const char *path, u32 *fsize);
int  sd_save_to_file(const void *buf, u32 size, const char *filename);

#endif
