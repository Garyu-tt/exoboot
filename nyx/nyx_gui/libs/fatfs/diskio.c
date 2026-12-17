/*-----------------------------------------------------------------------*/
/* Low level disk I/O module skeleton for FatFs                          */
/* (C) ChaN, 2016                                                        */
/* (C) CTCaer, 2018-2025                                                 */
/*-----------------------------------------------------------------------*/
/* If a working storage control module is available, it should be        */
/* attached to the FatFs via a glue function rather than modifying it.   */
/* This is an example of glue functions to attach various exsisting      */
/* storage control modules to the FatFs module with a defined API.       */
/*-----------------------------------------------------------------------*/

#include <string.h>

#include <bdk.h>

#include <libs/fatfs/diskio.h>	/* FatFs lower layer API */

static u32 sd_rsvd_sectors = 0;
static u32 ramdisk_sectors = 0;
static u32 bis_sectors     = 0;
static u32 emummc_sectors  = 0;

static bool bis_write_allowed = false;

/* Serialized FatFs registration lifetime. An explicit new registration
 * invalidates old filesystem objects via f_mount; never repin on an
 * implicit mount or a controller retry. Raw callers remain separate. */
enum sd_fence_phase { SD_FENCE_OFF, SD_FENCE_PENDING, SD_FENCE_PINNED, SD_FENCE_FAULT };
static enum sd_fence_phase sd_fence;
static struct sd_identity sd_mount_identity;
void disk_mount_event(BYTE pdrv,int registered)
{
    if (pdrv != DRIVE_SD) return;
    sd_fence = registered ? SD_FENCE_PENDING : SD_FENCE_OFF;
}
static int sd_disk_snapshot(struct sd_identity *out)
{
    if (sd_fence == SD_FENCE_FAULT) return 0;
    if (sd_fence == SD_FENCE_PINNED) {
        if (!sd_identity_matches(&sd_mount_identity)) {
            sd_fence = SD_FENCE_FAULT;
            return 0;
        }
        *out = sd_mount_identity;
        return 1;
    }
    if (!sd_identity_snapshot(out)) return 0;
    if (sd_fence == SD_FENCE_PENDING) {
        sd_mount_identity = *out;
        sd_fence = SD_FENCE_PINNED;
    }
    return 1;
}
static int sd_disk_matches(const struct sd_identity *id)
{
    if (!sd_identity_matches(id)) {
        if (sd_fence == SD_FENCE_PINNED) sd_fence = SD_FENCE_FAULT;
        return 0;
    }
    return sd_fence != SD_FENCE_FAULT;
}


/*-----------------------------------------------------------------------*/
/* Get Drive Status                                                      */
/*-----------------------------------------------------------------------*/
DSTATUS disk_status (
	BYTE pdrv		/* Physical drive nmuber to identify the drive */
)
{
    if (pdrv == DRIVE_SD) {
        struct sd_identity id;
        if (!sd_disk_snapshot(&id)) return STA_NOINIT;
    }
	return 0;
}

/*-----------------------------------------------------------------------*/
/* Inidialize a Drive                                                    */
/*-----------------------------------------------------------------------*/
DSTATUS disk_initialize (
	BYTE pdrv				/* Physical drive nmuber to identify the drive */
)
{
    return disk_status(pdrv);
}

/* Check the existing driver session, not a fresh CID query. Driver
 * retry/reinit can change the medium epoch; never report that I/O
 * as successful for the prior mount. No changes to write policy. */
static DRESULT sd_disk_transfer(DWORD sector, UINT count, void *buf, bool write)
{
    struct sd_identity id;
    if (!buf || !count) return RES_PARERR;
    if (!sd_disk_snapshot(&id)) return RES_NOTRDY;
    if (sector >= id.sectors || count > id.sectors - sector)
        return RES_PARERR;
    int rc = write ? sdmmc_storage_fat_write(sector, count, buf) :
                     sdmmc_storage_fat_read(sector, count, buf);
    if (!sd_disk_matches(&id)) return RES_NOTRDY;
    return rc ? RES_ERROR : RES_OK;
}

/*-----------------------------------------------------------------------*/
/* Read Sector(s)                                                        */
/*-----------------------------------------------------------------------*/
DRESULT disk_read (
	BYTE pdrv,		/* Physical drive nmuber to identify the drive */
	BYTE *buff,		/* Data buffer to store read data */
	DWORD sector,	/* Start sector in LBA */
	UINT count		/* Number of sectors to read */
)
{
	switch (pdrv)
	{
	case DRIVE_SD:
		return sd_disk_transfer(sector, count, (void *)buff, false);
	case DRIVE_RAM:
		return ram_disk_read(sector, count, (void *)buff);
	case DRIVE_EMMC:
		return sdmmc_storage_read(&emmc_storage, sector, count, (void *)buff);
	case DRIVE_BIS:
	case DRIVE_EMU:
		return nx_emmc_bis_read(sector, count, (void *)buff);
	}

	return RES_ERROR;
}

/*-----------------------------------------------------------------------*/
/* Write Sector(s)                                                       */
/*-----------------------------------------------------------------------*/
DRESULT disk_write (
	BYTE pdrv,			/* Physical drive nmuber to identify the drive */
	const BYTE *buff,	/* Data to be written */
	DWORD sector,		/* Start sector in LBA */
	UINT count			/* Number of sectors to write */
)
{
#ifdef EXO_LD16_SD_INPUTS
	if (sd_ld16_readonly_active())
		return RES_WRPRT;
#endif
	switch (pdrv)
	{
	case DRIVE_SD:
		return sd_disk_transfer(sector, count, (void *)buff, true);
	case DRIVE_RAM:
		return ram_disk_write(sector, count, (void *)buff);
	case DRIVE_EMMC:
		return RES_WRPRT;
	case DRIVE_BIS:
	case DRIVE_EMU:
		if (pdrv == DRIVE_BIS && !bis_write_allowed)
			return RES_WRPRT;
		return nx_emmc_bis_write(sector, count, (void *)buff);
	}

	return RES_ERROR;
}

/*-----------------------------------------------------------------------*/
/* Miscellaneous Functions                                               */
/*-----------------------------------------------------------------------*/
DRESULT disk_ioctl (
	BYTE pdrv,		/* Physical drive nmuber (0..) */
	BYTE cmd,		/* Control code */
	void *buff		/* Buffer to send/receive control data */
)
{
	DWORD *buf = (DWORD *)buff;

	switch (pdrv)
	{
	case DRIVE_SD: {
        struct sd_identity id;
        if (!sd_disk_snapshot(&id)) return RES_NOTRDY;
        switch (cmd)
        {
        case CTRL_SYNC: {
            int rc = sdmmc_storage_sd_ready(&sd_storage);
            if (!sd_disk_matches(&id)) return RES_NOTRDY;
            return rc ? RES_ERROR : RES_OK;
        }
        case GET_SECTOR_COUNT:
            if (!buf || sd_rsvd_sectors > id.sectors) return RES_PARERR;
            *buf = id.sectors - sd_rsvd_sectors;
            return RES_OK;
        case GET_BLOCK_SIZE:
            if (!buf) return RES_PARERR;
            *buf = 32768;
            return RES_OK;
        case GET_SECTOR_SIZE:
            if (!buff) return RES_PARERR;
            *(WORD *)buff = 512;
            return RES_OK;
        default:
            return RES_PARERR;
        }
    }

	case DRIVE_RAM:
		switch (cmd)
		{
		case GET_SECTOR_COUNT:
			*buf = ramdisk_sectors;
			break;
		case GET_BLOCK_SIZE:
			*buf = 2048; // Align to 1MB.
			break;
		}
		break;

	case DRIVE_BIS:
		switch (cmd)
		{
		case GET_SECTOR_COUNT:
			*buf = bis_sectors;
			break;
		case GET_BLOCK_SIZE:
			*buf = 32768; // Align to 16MB.
			break;
		}
		break;

	case DRIVE_EMU:
		switch (cmd)
		{
		case GET_SECTOR_COUNT:
			*buf = emummc_sectors;
			break;
		case GET_BLOCK_SIZE:
			*buf = 16384; // Align to 8MB (With BOOT0/1 data will be at 16MB BU).
			break;
		}
		break;

	default: // Catch all for unknown devices.
		switch (cmd)
		{
		case CTRL_SYNC:
			break;
		case GET_SECTOR_COUNT:
		case GET_BLOCK_SIZE:
			*buf = 0; // Zero value to force default or abort.
			break;
		}
		break;
	}

	return RES_OK;
}

DRESULT disk_set_info (
	BYTE pdrv,		/* Physical drive nmuber (0..) */
	BYTE cmd,		/* Control code */
	void *buff		/* Buffer to send/receive control data */
)
{
	DWORD *buf = (DWORD *)buff;

	if (cmd == SET_SECTOR_COUNT)
	{
		switch (pdrv)
		{
		case DRIVE_SD:
            if (!buf) return RES_PARERR;
			sd_rsvd_sectors = *buf;
			break;

		case DRIVE_RAM:
			ramdisk_sectors = *buf;
			break;

		case DRIVE_BIS:
			bis_sectors = *buf;
			break;

		case DRIVE_EMU:
			emummc_sectors = *buf;
			break;
		}
	}
	else if (cmd == SET_WRITE_PROTECT && pdrv == DRIVE_BIS)
		bis_write_allowed = *(bool *)buff;

	return RES_OK;
}
