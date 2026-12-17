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

#include <string.h>
#ifdef EXO_LD16_RAM_GUARD
#include <stdint.h>
#endif

#include "ramdisk.h"
#include "ld16_hold.h"
#include <libs/fatfs/diskio.h>
#include <libs/fatfs/ff.h>
#include <mem/heap.h>
#include <utils/types.h>

#include <memory_map.h>

static u32 disk_size = 0;
static bool disk_needs_unmount = false;

#ifdef EXO_LD16_RAM_GUARD
static u32 disk_guard_generation;
static bool disk_guard_active;

u32 ram_disk_guard_begin(void)
{
	if (disk_guard_active || disk_size || disk_needs_unmount ||
		disk_guard_generation == UINT32_MAX)
		return 0;

	disk_guard_active = true;
	return ++disk_guard_generation;
}

bool ram_disk_guard_held(u32 ticket)
{
	return disk_guard_active && ticket == disk_guard_generation;
}

#ifdef EXO_LD16_HOLD
static u32 pinned_ticket;
#ifdef EXO_LD16_FENCE
#include "../../exoboot/core/linux_direct16_ownership.h"
static u32 se_fence;
int ld16_se_submissions_blocked(void) { return se_fence != 0; }

/* One serialized BPMP owner. Snapshot the allocation instead of borrowing
 * the caller's array. Physical ownership, T210 carveouts and external DMA
 * must still be checked by the independent board provider. */
static struct exo_ld16_bank held_banks[EXO_LD16_MAX_BANKS];
static u32 held_count, last_bank_ticket;
int ld16_banks_busy(void) { return held_count!=0; }

int ld16_banks_pin(unsigned ticket,const struct exo_ld16_bank *banks,unsigned count)
{
	if (!banks || !count || count>EXO_LD16_MAX_BANKS || held_count ||
		se_fence!=ticket || !ld16_drivers_pinned(ticket) || ticket==last_bank_ticket)
		return 0;
	const uint64_t high=SKR_R228_PROFILE13_PHYSICAL_END;
	const uint64_t limit=DRAM_START+UINT64_C(8)*SZ_1G;
	uint64_t total=0, guest_end=0;
	for (unsigned i=0;i<count;++i) {
		const struct exo_ld16_bank *b=banks+i;
		uint64_t pa=b->backing_physical;
		if (b->flags || b->reserved || !b->bytes ||
			((b->bytes|pa|b->guest_base)&(EXO_LD16_ALIGNMENT-1u)) ||
			pa<high || pa>=limit || b->bytes>limit-pa ||
			(i ? b->guest_base<guest_end+EXO_LD16_ALIGNMENT : b->guest_base!=0) ||
			b->guest_base>=UINT64_C(0xe0000000) ||
			b->bytes>UINT64_C(0xe0000000)-b->guest_base)
			return 0;
		for (unsigned j=0;j<i;++j)
			if (pa<banks[j].backing_physical+banks[j].bytes &&
				banks[j].backing_physical<pa+b->bytes) return 0;
		total+=b->bytes;
		guest_end=b->guest_base+b->bytes;
	}
	if (total!=EXO_LD16_MIN_RAM) return 0;
	memcpy(held_banks,banks,count*sizeof *banks);
	last_bank_ticket=ticket;
	held_count=count;
	return 1;
}

int ld16_banks_held(unsigned ticket,const struct exo_ld16_bank *banks,unsigned count)
{
	return banks && count && count==held_count && count<=EXO_LD16_MAX_BANKS &&
		last_bank_ticket==ticket && se_fence==ticket && ld16_drivers_pinned(ticket) &&
		!memcmp(held_banks,banks,count*sizeof *banks);
}
/* There is no independent unlock entry point. The driver ticket, storage
 * exclusion and retained inputs stay live throughout run(), including its
 * checked CPU retirement. A failed callback quarantines both reservations. */
int ld16_with_fence(unsigned ticket, ld16_fenced_task run, void *context)
{
	if (se_fence || held_count || !run || !context || !ld16_drivers_pinned(ticket))
		return 0;
	se_fence = ticket;
	if (run(context, ticket) != 1 || se_fence != ticket || !ld16_drivers_pinned(ticket))
		return 0;
	if (held_count) {
		if (last_bank_ticket!=ticket || held_count>EXO_LD16_MAX_BANKS) return 0;
		memset(held_banks,0,sizeof held_banks);
		held_count=0;
	}
	se_fence = 0;
	return 1;
}
#endif

int ld16_drivers_blocked(void) { return pinned_ticket != 0; }
int ld16_drivers_pin(uint32_t ticket)
{
	if (pinned_ticket || !ticket || !ram_disk_guard_held(ticket))
		return 0;
	pinned_ticket = ticket;
	return 1;
}
int ld16_drivers_pinned(uint32_t ticket)
{
	return ticket && pinned_ticket == ticket && ram_disk_guard_held(ticket);
}
int ld16_drivers_unpin(uint32_t ticket)
{
#ifdef EXO_LD16_FENCE
	if (se_fence)
		return 0;
#endif
	if (!ld16_drivers_pinned(ticket))
		return 0;
	pinned_ticket = 0;
	return 1;
}
#endif

bool ram_disk_guard_end(u32 ticket)
{
	if (ld16_drivers_blocked() || !ram_disk_guard_held(ticket))
		return false;

	disk_guard_active = false;
	return true;
}
#endif

static bool _ram_disk_range_valid(u32 sector, u32 sector_count)
{
	u64 sector_off = (u64)sector << 9;
	u64 bytes_count = (u64)sector_count << 9;

	if (!disk_size || !sector_count || sector_off >= disk_size)
		return false;

	return bytes_count <= (u64)disk_size - sector_off;
}

int ram_disk_init(void *ram_fs, u32 ramdisk_size)
{
	int res = 0;

#ifdef EXO_LD16_RAM_GUARD
	if (disk_guard_active)
		return 1;
#endif
	if (disk_size || !ramdisk_size || ramdisk_size > RAM_DISK_SZ ||
		(ramdisk_size & (RAMDISK_SECTOR_SZ - 1)))
		return 1;

	disk_size = ramdisk_size;
	u32 sector_count = ramdisk_size >> 9;
	if (disk_set_info(DRIVE_RAM, SET_SECTOR_COUNT, &sector_count) != RES_OK)
		return 1;

	FATFS *ram_fatfs = (FATFS *)ram_fs;

	// If ramdisk is not raw, format it.
	if (ram_fs)
	{
		u8 *buf = malloc(0x400000);
		if (!buf)
			return 1;

		// Unmount ramdisk.
		disk_needs_unmount = true;
		res = f_unmount("ram:");

		// Format as exFAT w/ 32KB cluster with no MBR.
		if (!res)
			res = f_mkfs("ram:", FM_EXFAT | FM_SFD, RAMDISK_CLUSTER_SZ, buf, 0x400000);

		// Mount ramdisk.
		if (!res)
		{
			res = f_mount(ram_fatfs, "ram:", 1);
		}

		free(buf);
	}

	return res;
}

int ram_disk_deinit(void)
{
	if (!disk_size)
		return 0;

	if (disk_needs_unmount && f_unmount("ram:") != FR_OK)
		return 1;

	u32 sector_count = 0;
	if (disk_set_info(DRIVE_RAM, SET_SECTOR_COUNT, &sector_count) != RES_OK)
		return 1;

	disk_needs_unmount = false;
	disk_size = 0;

	return 0;
}

bool ram_disk_is_active(void)
{
	return disk_size != 0;
}

u32 ram_disk_get_size()
{
	return disk_size;
}

int ram_disk_read(u32 sector, u32 sector_count, void *buf)
{
	if (!buf || !_ram_disk_range_valid(sector, sector_count))
		return 1;

	u32 sector_off = RAM_DISK_ADDR + (sector << 9);
	u32 bytes_count = sector_count << 9;
	memcpy(buf, (void *)(uptr)sector_off, bytes_count);

	return 0;
}

int ram_disk_write(u32 sector, u32 sector_count, const void *buf)
{
	if (!buf || !_ram_disk_range_valid(sector, sector_count))
		return 1;

	u32 sector_off = RAM_DISK_ADDR + (sector << 9);
	u32 bytes_count = sector_count << 9;
	memcpy((void *)(uptr)sector_off, buf, bytes_count);

	return 0;
}
