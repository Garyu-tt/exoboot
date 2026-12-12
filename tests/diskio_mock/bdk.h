/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef TEST_DISKIO_BDK_H
#define TEST_DISKIO_BDK_H
#include <utils/types.h>
#include <storage/sd_identity.h>
typedef struct { u32 sec_cnt; } sdmmc_storage_t;
extern sdmmc_storage_t sd_storage,emmc_storage;
int sd_identity_snapshot(struct sd_identity *);
int sd_identity_matches(const struct sd_identity *);
int sdmmc_storage_read(sdmmc_storage_t *,u32,u32,void *);
int sdmmc_storage_write(sdmmc_storage_t *,u32,u32,void *);
int sdmmc_storage_fat_read(u32,u32,void *);
int sdmmc_storage_fat_write(u32,u32,void *);
int sdmmc_storage_sd_ready(sdmmc_storage_t *);
int ram_disk_read(u32,u32,void *);
int ram_disk_write(u32,u32,void *);
int nx_emmc_bis_read(u32,u32,void *);
int nx_emmc_bis_write(u32,u32,void *);
#endif
