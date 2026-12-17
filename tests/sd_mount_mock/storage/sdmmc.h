/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef TEST_SDMMC_H
#define TEST_SDMMC_H
#include <utils/types.h>
#define SDMMC_DAT_BLOCKSIZE 512
#define SDMMC_1 0
#define SDMMC_BUS_WIDTH_1 1
#define SDMMC_BUS_WIDTH_4 4
#define SDHCI_TIMING_SD_HS25 1
#define SDHCI_TIMING_UHS_SDR82 2
#define SDHCI_TIMING_UHS_SDR104 3
typedef struct { int unused; } sdmmc_t;
typedef struct { int initialized; u32 sec_cnt; u8 raw_cid[16]; } sdmmc_storage_t;
int clock_sdmmc_is_active(u32 id);
static inline bool sdmmc_storage_is_quiesced_for(const sdmmc_storage_t *storage, u32 id)
{
    /* Like the driver, a detached context still needs the CAR gate off. */
    return storage && id == SDMMC_1 && !storage->initialized && !clock_sdmmc_is_active(id);
}
int sdmmc_storage_init_sd(sdmmc_storage_t *,sdmmc_t *,u32,u32);
int sdmmc_storage_end(sdmmc_storage_t *);
int sdmmc_storage_read(sdmmc_storage_t *,u32,u32,void *);
int sdmmc_storage_write(sdmmc_storage_t *,u32,u32,void *);
int sdmmc_storage_fat_read(u32,u32,void *);
int sdmmc_storage_fat_write(u32,u32,void *);
int sdmmc_storage_sd_ready(sdmmc_storage_t *);
#endif
