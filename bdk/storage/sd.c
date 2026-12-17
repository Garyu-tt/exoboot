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

#include <storage/sd.h>
#include "ld16_hold.h"
#include <storage/sdmmc.h>
#include <storage/sdmmc_driver.h>
#include <gfx_utils.h>
#include <libs/fatfs/ff.h>
#include <mem/heap.h>

#ifndef BDK_SDMMC_UHS_DDR200_SUPPORT
#define SD_DEFAULT_SPEED SD_UHS_SDR104
#else
#define SD_DEFAULT_SPEED SD_UHS_DDR208
#endif

static bool sd_mounted = false;
static bool sd_init_done = false;
static bool insertion_event = false;
static struct sd_identity_state sd_identity_state;
#if defined(FF_SD_MOUNT_FENCE) && FF_SD_MOUNT_FENCE
enum sd_fat_phase { SD_FAT_IDLE,SD_FAT_HELD,SD_FAT_FAULT };
static enum sd_fat_phase sd_fat_phase;
static uint64_t sd_fat_generation;
static struct sd_identity sd_fat_identity;
#endif
static u16  sd_errors[3] = { 0 }; // Init and Read/Write errors.
static u32  sd_mode = SD_DEFAULT_SPEED;


sdmmc_t sd_sdmmc;
sdmmc_storage_t sd_storage;
FATFS sd_fs;

void sd_error_count_increment(u8 type)
{
	switch (type)
	{
	case SD_ERROR_INIT_FAIL:
		sd_errors[0]++;
		break;
	case SD_ERROR_RW_FAIL:
		sd_errors[1]++;
		break;
	case SD_ERROR_RW_RETRY:
		sd_errors[2]++;
		break;
	}
}

u16 *sd_get_error_count()
{
	return sd_errors;
}

bool sd_get_card_removed()
{
    if (insertion_event && !sdmmc_get_sd_inserted()) {
        sdi_invalidate(&sd_identity_state);
        return true;
    }

	return false;
}

bool sd_get_card_initialized()
{
	return sd_init_done;
}

bool sd_get_card_mounted()
{
	return sd_mounted;
}

u32 sd_get_mode()
{
	return sd_mode;
}

/* An opted-in protected FAT session cannot be reinitialized in place.
 * No global ownership claim for legacy unguarded registrations. */
int sd_guard_active(void)
{
#if defined(FF_SD_MOUNT_FENCE) && FF_SD_MOUNT_FENCE
    return f_volume_registered(&sd_fs,"0:") && sd_fs.guarded_mount;
#else
    return 0;
#endif
}
int sd_init_retry(bool power_cycle)
{
    if (ld16_drivers_blocked()) return 1;
    if (sd_guard_active()) return 1;
    sdi_invalidate(&sd_identity_state);
	u32 bus_width = SDMMC_BUS_WIDTH_4;
#ifndef BDK_SDMMC_UHS_DDR200_SUPPORT
	u32 type = SDHCI_TIMING_UHS_SDR104;
#else
	u32 type = SDHCI_TIMING_UHS_DDR200;
#endif

	// Power cycle SD card.
	if (power_cycle)
	{
		sd_mode--;
		sdmmc_storage_end(&sd_storage);
	}

	// Get init parameters.
	switch (sd_mode)
	{
	case SD_INIT_FAIL: // Reset to max.
		return 1;

	case SD_1BIT_HS25:
		bus_width = SDMMC_BUS_WIDTH_1;
		type = SDHCI_TIMING_SD_HS25;
		break;

	case SD_4BIT_HS25:
		type = SDHCI_TIMING_SD_HS25;
		break;

	case SD_UHS_SDR82:
		type = SDHCI_TIMING_UHS_SDR82;
		break;

	case SD_UHS_SDR104:
		type = SDHCI_TIMING_UHS_SDR104;
		break;

#ifdef BDK_SDMMC_UHS_DDR200_SUPPORT
	case SD_UHS_DDR208:
		type = SDHCI_TIMING_UHS_DDR200;
		break;
#endif

	default:
		sd_mode = SD_DEFAULT_SPEED;
		break;
	}

	int res = sdmmc_storage_init_sd(&sd_storage, &sd_sdmmc, bus_width, type);
	if (!res)
	{
		sd_init_done    = true;
		insertion_event = true;
        (void)sdi_init(&sd_identity_state,sd_storage.raw_cid,sd_storage.sec_cnt);
	}
	else
		sd_init_done = false;

	return res;
}

int sd_initialize(bool power_cycle)
{
    if (ld16_drivers_blocked()) return 1;
    if (sd_guard_active()) return 1;
    sdi_invalidate(&sd_identity_state);
	if (power_cycle)
		sdmmc_storage_end(&sd_storage);

	int res = sd_init_retry(false);

	while (true)
	{
		if (!res)
			return 0;
		else if (!sdmmc_get_sd_inserted()) // SD Card is not inserted.
		{
			sd_mode = SD_DEFAULT_SPEED;
			break;
		}
		else
		{
			sd_errors[SD_ERROR_INIT_FAIL]++;

			if (sd_mode == SD_INIT_FAIL)
				break;
			else
				res = sd_init_retry(true);
		}
	}

	sdmmc_storage_end(&sd_storage);

	return 1;
}

int sd_mount()
{
    if (ld16_drivers_blocked()) return 1;
#if defined(FF_SD_MOUNT_FENCE) && FF_SD_MOUNT_FENCE
    if (sd_fat_phase != SD_FAT_IDLE) return 1;
#endif
#if defined(FF_SD_MOUNT_FENCE) && FF_SD_MOUNT_FENCE
    if (f_volume_registered(&sd_fs,"0:")) {
        /* Never reset a faulted registration via the mount fast path. */
        if (!sd_init_done || !f_volume_ready(&sd_fs,"0:")) return 1;
        sd_mounted = true;
        return 0;
    }
    sd_mounted = false;
#else
	if (sd_init_done && sd_mounted)
		return 0;
#endif

	int res = 0;

	if (!sd_init_done)
		res = sd_initialize(false);

	if (res)
	{
		gfx_con.mute = false;
		EPRINTF("Failed to init SD card.");
		if (!sdmmc_get_sd_inserted())
			EPRINTF("Make sure that it is inserted.");
		else
			EPRINTF("SD Card Reader is not properly seated!");
	}
	else
	{
		if (!sd_mounted)
			res = f_mount(&sd_fs, "0:", 1); // Volume 0 is SD.
		if (res == FR_OK)
		{
			sd_mounted = true;
			return 0;
		}
		else
		{
#if defined(FF_SD_MOUNT_FENCE) && FF_SD_MOUNT_FENCE
            /* f_mount registers even when immediate mount fails. Retire
             * only this failed new registration, not another volume. */
            if (f_volume_registered(&sd_fs,"0:"))
                (void)f_unmount("0:");
#endif
			gfx_con.mute = false;
			EPRINTFARGS("Failed to mount SD card (FatFS Error %d).\nMake sure that a FAT partition exists..", res);
		}
	}

	return 1;
}

static void _sd_deinit(bool deinit)
{
#if defined(FF_SD_MOUNT_FENCE) && FF_SD_MOUNT_FENCE
    if (sd_fat_phase != SD_FAT_IDLE) return;
#endif
#if defined(FF_SD_MOUNT_FENCE) && FF_SD_MOUNT_FENCE
    /* Registration outlives controller initialization on some failures.
     * A guarded refusal must not be followed by controller shutdown. */
    if (f_volume_registered(&sd_fs,"0:") && f_unmount("0:") != FR_OK)
        return;
    sd_mounted = false;
#endif
	if (deinit)
	{
		insertion_event = false;
        sdi_invalidate(&sd_identity_state);
		if (sd_mode == SD_INIT_FAIL)
			sd_mode = SD_DEFAULT_SPEED;
	}

	if (sd_init_done)
	{
#if !defined(FF_SD_MOUNT_FENCE) || !FF_SD_MOUNT_FENCE
		if (sd_mounted)
			f_unmount("0:"); // Volume 0 is SD.
#endif

		if (deinit)
		{
			sdmmc_storage_end(&sd_storage);
			sd_init_done = false;
		}
	}
	sd_mounted = false;
}

/* Cached CID, capacity and volatile init epoch. No additional command.
 * Presence is sampled at call time; unobserved removal is not detected. */
static int _sd_identity_observe(void)
{
    return sdi_observe(&sd_identity_state,sdmmc_get_sd_inserted(),
        sd_init_done && sd_storage.initialized,sd_storage.raw_cid,sd_storage.sec_cnt);
}
int sd_identity_snapshot(struct sd_identity *out)
{
    return _sd_identity_observe() && sdi_snapshot(&sd_identity_state,out);
}
void sd_identity_invalidate(void)
{
    sdi_invalidate(&sd_identity_state);
}
int sd_identity_matches(const struct sd_identity *id)
{
    return _sd_identity_observe() && sdi_matches(&sd_identity_state,id);
}

/* Opt-in strict retirement path. Not a lock: caller must already hold
 * exclusive SD ownership, with every FIL/DIR closed and DMA retired.
 * Keep mounted bookkeeping on failure; never silently discard caches.
 * Existing legacy callers are deliberately unchanged. */
#if !FF_FS_READONLY && !FF_FS_REENTRANT
static int _sd_unmount_checked(void)
{
    struct sd_identity id;
    if (!f_volume_ready(&sd_fs,"0:") || !sd_identity_snapshot(&id))
        return 1;
    if (f_sync_volume(&sd_fs) != FR_OK ||
        !sd_identity_matches(&id) ||
        sdmmc_storage_sd_ready(&sd_storage) ||
        !sd_identity_matches(&id) ||
        (sd_fs.guarded_mount ? f_unmount_guarded(&sd_fs) : f_unmount("0:")) != FR_OK)
        return 1;
    sd_mounted = false;
    return 0;
}
int sd_unmount_checked(void)
{
#if defined(FF_SD_MOUNT_FENCE) && FF_SD_MOUNT_FENCE
    if (sd_fat_phase != SD_FAT_IDLE) return 1;
#endif
    return _sd_unmount_checked();
}
#if defined(FF_SD_MOUNT_FENCE) && FF_SD_MOUNT_FENCE
/* Requires a fresh mount, not adoption of another client's registration.
 * Serialized caller must prevent other FatFs users during the lease.
 * A token is cooperative lifetime accounting, not an auth capability. */
int sd_fat_begin(struct sd_fat_ticket *out)
{
    if (ld16_drivers_blocked()) return 0;
    if (sd_fat_phase == SD_FAT_FAULT) return -1;
    if (!out || sd_fat_phase != SD_FAT_IDLE || f_volume_occupied("0:"))
        return 0;
    if (sd_fat_generation == UINT64_MAX) {
        sd_fat_phase = SD_FAT_FAULT;
        return -1;
    }
    if (sd_mount()) return 0;
    if (f_guard_volume(&sd_fs) != FR_OK ||
        !sd_identity_snapshot(&sd_fat_identity)) {
        sd_fat_phase = SD_FAT_FAULT;
        return -1;
    }
    sd_fat_generation++;
    sd_fat_phase = SD_FAT_HELD;
    out->generation = sd_fat_generation;
    return 1;
}
int sd_fat_current(const struct sd_fat_ticket *ticket)
{
    if (!ticket || !ticket->generation || ticket->generation != sd_fat_generation ||
        sd_fat_phase != SD_FAT_HELD) return 0;
    if (!sd_guard_active() || !sd_identity_matches(&sd_fat_identity) ||
        !f_volume_ready(&sd_fs,"0:")) {
        sd_fat_phase = SD_FAT_FAULT;
        return 0;
    }
    return 1;
}
int sd_fat_end(const struct sd_fat_ticket *ticket)
{
    if (!sd_fat_current(ticket)) return 0;
    /* Busy handles are a clean refusal, not an uncertain write. */
    if (sd_fs.open_handles) return 0;
    if (_sd_unmount_checked()) {
        sd_fat_phase = SD_FAT_FAULT;
        return 0;
    }
    sd_fat_phase = SD_FAT_IDLE;
    return 1;
}
#endif
#endif

void sd_unmount() { _sd_deinit(false); }
void sd_end()     { _sd_deinit(true); }

bool sd_is_quiesced(void)
{
#if defined(FF_SD_MOUNT_FENCE) && FF_SD_MOUNT_FENCE
	if (sd_fat_phase != SD_FAT_IDLE || f_volume_registered(&sd_fs, "0:"))
		return false;
#endif

	return !sd_mounted && !sd_init_done &&
		sdmmc_storage_is_quiesced_for(&sd_storage, SDMMC_1);
}

#ifdef EXO_LD16_SD_INPUTS
/* The serialized reader sets this before mounting. A failed teardown
 * never drops write protection, even if no file was opened. */
static bool sd_ld16_readonly;
int sd_ld16_readonly_begin(void)
{
    if (sd_ld16_readonly || sd_fat_phase != SD_FAT_IDLE || sd_mounted ||
        f_volume_occupied("0:") || sd_fs.open_handles || sd_fs.guarded_mount ||
        sd_fs.wflag || (sd_fs.fsi_flag & 1)) return 0;
    sd_ld16_readonly = true;
    return 1;
}
int sd_ld16_readonly_active(void) { return sd_ld16_readonly; }
int sd_ld16_readonly_end(void)
{
    if (ld16_drivers_blocked()) return 0;
    if (!sd_ld16_readonly || !sd_is_quiesced() || f_volume_occupied("0:"))
        return 0;
    sd_ld16_readonly = false;
    return 1;
}
#endif

#ifdef EXO_LD16_SD_TRIAL
#include <soc/t210.h>
/* No mount, status command or unmount. Only the fixed SDMMC1 instance
 * can be considered for the single unmounted controller trial. */
bool sd_ld16_controller_ready(void)
{
    return sd_fat_phase == SD_FAT_IDLE && sd_init_done && !sd_mounted &&
        !f_volume_occupied("0:") && !sd_fs.guarded_mount && !sd_fs.open_handles &&
        !sd_fs.wflag && !(sd_fs.fsi_flag & 1) &&
        sd_storage.initialized && sd_storage.rca && sd_storage.sdmmc == &sd_sdmmc &&
        sd_sdmmc.id == SDMMC_1 && (uptr)sd_sdmmc.regs == SDMMC_BASE &&
        sd_sdmmc.t210b01 && sd_sdmmc.card_clock && sd_sdmmc.card_clock_enabled &&
        !sd_sdmmc.clock_stopped && clock_sdmmc_is_active(SDMMC_1) &&
        sdmmc_get_sd_inserted();
}
#endif

int sd_end_checked(void)
{
#if defined(FF_SD_MOUNT_FENCE) && FF_SD_MOUNT_FENCE
	/* A protected or in-flight FAT session owns the controller. */
	if (sd_fat_phase != SD_FAT_IDLE || sd_guard_active())
		return 1;
	if (f_volume_registered(&sd_fs, "0:") && f_unmount("0:") != FR_OK)
		return 1;
#else
	if (sd_mounted && f_unmount("0:") != FR_OK)
		return 1;
#endif

	sd_mounted = false;
	if (sdmmc_storage_end(&sd_storage))
		return 1;

	sd_init_done = false;
	insertion_event = false;
	sdi_invalidate(&sd_identity_state);
	if (sd_mode == SD_INIT_FAIL)
		sd_mode = SD_DEFAULT_SPEED;

	return sd_is_quiesced() ? 0 : 1;
}

bool sd_is_gpt()
{
	return sd_fs.part_type;
}

void *sd_file_read(const char *path, u32 *fsize)
{
	FIL fp;
	if (!sd_get_card_mounted())
		return NULL;

	if (f_open(&fp, path, FA_READ) != FR_OK)
		return NULL;

	u32 size = f_size(&fp);
	if (fsize)
		*fsize = size;

	void *buf = malloc(size);

	if (f_read(&fp, buf, size, NULL) != FR_OK)
	{
		free(buf);
		f_close(&fp);

		return NULL;
	}

	f_close(&fp);

	return buf;
}

int sd_save_to_file(const void *buf, u32 size, const char *filename)
{
	FIL fp;
	u32 res = 0;
	if (!sd_get_card_mounted())
		return FR_DISK_ERR;

	res = f_open(&fp, filename, FA_CREATE_ALWAYS | FA_WRITE);
	if (res)
	{
		EPRINTFARGS("Error (%d) creating file\n%s.\n", res, filename);
		return res;
	}

	f_write(&fp, buf, size, NULL);
	f_close(&fp);

	return 0;
}
