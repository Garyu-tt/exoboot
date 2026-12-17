/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>

#include "exoboot_storage_gfx_stub.h"
#include <libs/fatfs/diskio.h>
#include <libs/fatfs/ff.h>
#include <memory_map.h>
#include <storage/emmc.h>
#include <storage/ramdisk.h>
#include <storage/sd.h>
#include <storage/sdmmc.h>

#include "../bootloader/skrillex_r228_profile13_platform_ownership.h"

extern int printf(const char *format, ...);

static FRESULT ram_unmount_result = FR_OK;
static FRESULT sd_unmount_result = FR_OK;
static FRESULT mount_result = FR_OK;
static FRESULT mkfs_result = FR_OK;
static DRESULT set_info_result = RES_OK;
static u32 ram_sector_count;
static unsigned ram_unmount_calls;
static unsigned sd_unmount_calls;
static unsigned set_info_calls;
static int sdmmc_clock_active[4];
static int storage_end_result;
static bool storage_end_leave_clock_active;
static unsigned storage_end_calls;
static bool usb_ums_active;
static bool usb_dma_idle = true;

exoboot_storage_gfx_con_t gfx_con;

bool usb_device_gadget_ums_is_active(void)
{
	return usb_ums_active;
}

bool usb_device_dma_is_quiesced(void)
{
	return usb_dma_idle;
}

int clock_sdmmc_is_active(u32 id)
{
	assert(id == SDMMC_1 || id == SDMMC_2 || id == SDMMC_4);
	return sdmmc_clock_active[id];
}

void gfx_eputs(const char *text)
{
	(void)text;
}

void gfx_printf(const char *format, ...)
{
	(void)format;
}

bool sdmmc_get_sd_inserted(void)
{
	return true;
}

int sdmmc_storage_init_sd(sdmmc_storage_t *storage, sdmmc_t *controller,
	u32 bus_width, u32 type)
{
	(void)bus_width;
	(void)type;

	storage->sdmmc = controller;
	storage->initialized = 1;
	controller->regs = (t210_sdmmc_t *)(uptr)1;
	controller->id = SDMMC_1;
	controller->clock_stopped = 0;
	controller->card_clock_enabled = 1;
	sdmmc_clock_active[SDMMC_1] = 1;

	return 0;
}

int sdmmc_storage_end(sdmmc_storage_t *storage)
{
	storage_end_calls++;
	if (storage_end_result)
		return storage_end_result;

	if (storage->sdmmc)
	{
		storage->initialized = 0;
		storage->sdmmc->clock_stopped = 1;
		storage->sdmmc->card_clock_enabled = 0;
		if (!storage_end_leave_clock_active)
			sdmmc_clock_active[storage->sdmmc->id] = 0;
	}

	return 0;
}

FRESULT f_mount(FATFS *fs, const TCHAR *path, BYTE opt)
{
	(void)path;
	(void)opt;

	if (!fs)
	{
		if (path[0] == 'r')
		{
			ram_unmount_calls++;
			return ram_unmount_result;
		}

		sd_unmount_calls++;
		return sd_unmount_result;
	}

	return mount_result;
}

FRESULT f_mkfs(const TCHAR *path, BYTE opt, DWORD au, void *work, UINT len)
{
	(void)path;
	(void)opt;
	(void)au;
	(void)work;
	(void)len;

	return mkfs_result;
}

DRESULT disk_set_info(BYTE pdrv, BYTE cmd, void *buff)
{
	assert(pdrv == DRIVE_RAM);
	assert(cmd == SET_SECTOR_COUNT);
	set_info_calls++;

	if (set_info_result == RES_OK)
		ram_sector_count = *(u32 *)buff;

	return set_info_result;
}

static void check_sdmmc_quiescence_contract(void)
{
	sdmmc_storage_t storage = { 0 };
	sdmmc_t controller = { 0 };

	assert(!sdmmc_storage_is_quiesced(NULL));
	assert(sdmmc_storage_is_quiesced(&storage));
	assert(sdmmc_storage_is_quiesced_for(&storage, SDMMC_1));
	sdmmc_clock_active[SDMMC_1] = 1;
	assert(!sdmmc_storage_is_quiesced_for(&storage, SDMMC_1));
	sdmmc_clock_active[SDMMC_1] = 0;
	assert(!sdmmc_storage_is_quiesced_for(&storage, SDMMC_3));

	storage.initialized = 1;
	assert(!sdmmc_storage_is_quiesced(&storage));
	storage.initialized = 0;

	storage.sdmmc = &controller;
	assert(!sdmmc_storage_is_quiesced(&storage));
	controller.regs = (t210_sdmmc_t *)(uptr)1;
	assert(!sdmmc_storage_is_quiesced(&storage));
	controller.clock_stopped = 1;
	assert(sdmmc_storage_is_quiesced(&storage));
	assert(sdmmc_storage_is_quiesced_for(&storage, SDMMC_1));
	assert(!sdmmc_storage_is_quiesced_for(&storage, SDMMC_4));
	controller.card_clock_enabled = 1;
	assert(!sdmmc_storage_is_quiesced(&storage));
	controller.card_clock_enabled = 0;
	sdmmc_clock_active[SDMMC_1] = 1;
	assert(!sdmmc_storage_is_quiesced(&storage));
	sdmmc_clock_active[SDMMC_1] = 0;

	storage.initialized = 1;
	assert(!sdmmc_storage_is_quiesced(&storage));
	storage.initialized = 0;
	controller.clock_stopped = 2;
	assert(!sdmmc_storage_is_quiesced(&storage));
	controller.clock_stopped = 1;
	controller.id = SDMMC_3;
	assert(!sdmmc_storage_is_quiesced(&storage));
	controller.id = SDMMC_4 + 1;
	assert(!sdmmc_storage_is_quiesced(&storage));
}

static void check_checked_end_wrappers(void)
{
	unsigned calls_before;

	/* Pointer-less contexts must still reject a controller left active. */
	sdmmc_clock_active[SDMMC_1] = 1;
	assert(sd_end_checked() != 0);
	assert(!sd_is_quiesced());
	sdmmc_clock_active[SDMMC_1] = 0;
	assert(sd_end_checked() == 0);

	sdmmc_clock_active[SDMMC_4] = 1;
	assert(emmc_end_checked() != 0);
	assert(!emmc_is_quiesced());
	sdmmc_clock_active[SDMMC_4] = 0;
	assert(emmc_end_checked() == 0);

	/* SD unmount failure is reported before the lower end is attempted. */
	assert(sd_mount() == 0);
	assert(sd_get_card_mounted());
	calls_before = storage_end_calls;
	sd_unmount_result = FR_DISK_ERR;
	assert(sd_end_checked() != 0);
	assert(sd_get_card_mounted());
	assert(storage_end_calls == calls_before);
	sd_unmount_result = FR_OK;

	/* A lower failure preserves the active state for an explicit retry. */
	storage_end_result = 1;
	assert(sd_end_checked() != 0);
	assert(sd_storage.initialized == 1);
	assert(!sd_is_quiesced());
	storage_end_result = 0;
	assert(sd_end_checked() == 0);
	assert(sd_is_quiesced());
	assert(sd_unmount_calls == 2);

	/* eMMC propagates lower failure and rechecks CAR after reported success. */
	emmc_storage.sdmmc = &emmc_sdmmc;
	emmc_storage.initialized = 1;
	emmc_sdmmc.regs = (t210_sdmmc_t *)(uptr)1;
	emmc_sdmmc.id = SDMMC_4;
	emmc_sdmmc.clock_stopped = 0;
	emmc_sdmmc.card_clock_enabled = 1;
	sdmmc_clock_active[SDMMC_4] = 1;
	storage_end_result = 1;
	assert(emmc_end_checked() != 0);
	assert(emmc_storage.initialized == 1);
	storage_end_result = 0;
	storage_end_leave_clock_active = true;
	assert(emmc_end_checked() != 0);
	assert(!emmc_is_quiesced());
	storage_end_leave_clock_active = false;
	assert(emmc_end_checked() == 0);
	assert(emmc_is_quiesced());
}

static void check_ram_disk_ownership_contract(void)
{
	u8 byte = 0;
	FATFS ram_fs = { 0 };

	assert(!ram_disk_is_active());
	assert(ram_disk_get_size() == 0);
	assert(ram_disk_deinit() == 0);
	assert(ram_disk_init(NULL, 0) != 0);
	assert(ram_disk_init(NULL, RAMDISK_SECTOR_SZ - 1) != 0);
	assert(ram_disk_init(NULL, RAM_DISK_SZ + RAMDISK_SECTOR_SZ) != 0);
	assert(!ram_disk_is_active());

	assert(ram_disk_init(NULL, 8 * RAMDISK_SECTOR_SZ) == 0);
	assert(ram_disk_is_active());
	assert(ram_disk_get_size() == 8 * RAMDISK_SECTOR_SZ);
	assert(ram_sector_count == 8);
	assert(ram_disk_init(NULL, RAMDISK_SECTOR_SZ) != 0);

	/* Invalid spans must fail before touching the physical RAM aperture. */
	assert(ram_disk_read(0, 0, &byte) != 0);
	assert(ram_disk_read(8, 1, &byte) != 0);
	assert(ram_disk_read(7, 2, &byte) != 0);
	assert(ram_disk_read(0xffffffffu, 1, &byte) != 0);
	assert(ram_disk_write(0, 1, NULL) != 0);

	set_info_result = RES_ERROR;
	assert(ram_disk_deinit() != 0);
	assert(ram_disk_is_active());
	set_info_result = RES_OK;
	assert(ram_disk_deinit() == 0);
	assert(!ram_disk_is_active());
	assert(ram_sector_count == 0);
	assert(ram_disk_read(0, 1, &byte) != 0);
	assert(ram_disk_write(0, 1, &byte) != 0);

	/* A failed init-time detach also keeps cleanup responsibility active. */
	ram_unmount_result = FR_DISK_ERR;
	assert(ram_disk_init(&ram_fs, 8 * RAMDISK_SECTOR_SZ) != 0);
	assert(ram_disk_is_active());
	ram_unmount_result = FR_OK;
	assert(ram_disk_deinit() == 0);
	assert(!ram_disk_is_active());

	/* A mounted disk retains ownership when unmount or metadata reset fails. */
	assert(ram_disk_init(&ram_fs, 8 * RAMDISK_SECTOR_SZ) == 0);
	assert(ram_disk_is_active());
	ram_unmount_result = FR_DISK_ERR;
	assert(ram_disk_deinit() != 0);
	assert(ram_disk_is_active());
	ram_unmount_result = FR_OK;
	set_info_result = RES_ERROR;
	assert(ram_disk_deinit() != 0);
	assert(ram_disk_is_active());
	set_info_result = RES_OK;
	assert(ram_disk_deinit() == 0);
	assert(!ram_disk_is_active());

	assert(ram_unmount_calls == 6);
	assert(set_info_calls == 8);
}

#ifdef EXO_LD16_RAM_GUARD
static void check_ram_disk_guard(void)
{
	FATFS ram_fs = { 0 };
	const unsigned info_before = set_info_calls;
	const unsigned detach_before = ram_unmount_calls;

	assert(!ram_disk_guard_held(0) && !ram_disk_guard_end(0));
	const u32 first = ram_disk_guard_begin();
	assert(first == 1 && ram_disk_guard_held(first));
	assert(!ram_disk_guard_begin() && !ram_disk_guard_end(0));
	assert(ram_disk_init(&ram_fs, RAMDISK_SECTOR_SZ) != 0);
	assert(ram_disk_deinit() == 0 && ram_disk_guard_held(first));
	assert(ram_disk_init(NULL, RAMDISK_SECTOR_SZ) != 0);
	assert(!ram_disk_is_active() && !ram_disk_get_size() && !ram_sector_count);
	assert(set_info_calls == info_before && ram_unmount_calls == detach_before);
	assert(ram_disk_guard_end(first) && !ram_disk_guard_held(first));
	assert(!ram_disk_guard_end(first));

	assert(ram_disk_init(NULL, RAMDISK_SECTOR_SZ) == 0);
	assert(!ram_disk_guard_begin() && ram_disk_is_active());
	assert(ram_disk_deinit() == 0 && set_info_calls == info_before + 2);
	const u32 second = ram_disk_guard_begin();
	assert(second == first + 1 && !ram_disk_guard_held(first));
	assert(!ram_disk_guard_end(first) && ram_disk_guard_held(second));
	assert(ram_disk_guard_end(second) && !ram_disk_guard_held(second));
}
#endif

static void check_integrated_platform_observation(void)
{
	assert(!ram_disk_is_active());
	assert(sd_is_quiesced());
	assert(emmc_is_quiesced());
	assert(skr_r228_profile13_platform_storage_is_quiesced());

	usb_ums_active = true;
	assert(!skr_r228_profile13_platform_storage_is_quiesced());
	usb_ums_active = false;
	usb_dma_idle = false;
	assert(!skr_r228_profile13_platform_storage_is_quiesced());
	usb_dma_idle = true;
	assert(skr_r228_profile13_platform_storage_is_quiesced());
}

int main(void)
{
	check_sdmmc_quiescence_contract();
	check_checked_end_wrappers();
	check_ram_disk_ownership_contract();
#ifdef EXO_LD16_RAM_GUARD
	check_ram_disk_guard();
#endif
	check_integrated_platform_observation();

	printf("Exoboot storage quiescence and RAM-disk ownership: PASS\n");
	return 0;
}
