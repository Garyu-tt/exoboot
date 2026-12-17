/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef TEST_MOUNT_BDK_H
#define TEST_MOUNT_BDK_H
#include <storage/sd.h>
extern sdmmc_storage_t emmc_storage;
#include <storage/ramdisk.h>
int nx_emmc_bis_read(u32,u32,void *);
int nx_emmc_bis_write(u32,u32,void *);
#endif
