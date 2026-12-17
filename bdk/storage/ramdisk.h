/*
 * Ramdisk driver for Tegra X1
 *
 * Copyright (c) 2019-2021 CTCaer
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

#ifndef RAM_DISK_H
#define RAM_DISK_H

#include <utils/types.h>

#define RAMDISK_CLUSTER_SZ 32768
#define RAMDISK_SECTOR_SZ  512

#ifdef EXO_LD16_RAM_GUARD
/* Serialized BPMP callers only. Blocks this driver's initialization.
 * Provides no thread synchronization or ownership of physical memory.
 * Zero indicates refusal. Tickets are never reused during this boot. */
u32 ram_disk_guard_begin(void);
bool ram_disk_guard_held(u32 ticket);
bool ram_disk_guard_end(u32 ticket);
#endif

int ram_disk_init(void *ram_fs, u32 ramdisk_size);
int ram_disk_deinit(void);
bool ram_disk_is_active(void);
u32 ram_disk_get_size();
int ram_disk_read(u32 sector, u32 sector_count, void *buf);
int ram_disk_write(u32 sector, u32 sector_count, const void *buf);

#endif
