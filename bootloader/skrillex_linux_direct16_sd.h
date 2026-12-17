/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT16_SD_H
#define EXOBOOT_LINUX_DIRECT16_SD_H

#include "skrillex_r228_profile13_platform_ownership.h"
#include "../bdk/usb/usb_session.h"
#include "../exoboot/remote/linux_direct14_lab.h"
#include "../exoboot/remote/linux_direct14_transaction.h"

#if !defined(FF_SD_MOUNT_FENCE) || !FF_SD_MOUNT_FENCE || FF_FS_READONLY || FF_FS_REENTRANT
#error "LD16 storage retirement requires Nyx guarded FAT transactions"
#endif

extern bool nyx_payload_chainloader_is_inactive(void);

struct exo_ld16_sd_stage {
    struct sd_fat_ticket ticket;
#ifdef EXO_LD16_RAM_GUARD
    u32 ram_ticket;
#endif
    unsigned quarantined;
};

enum exo_ld16_sd_end {
    EXO_LD16_SD_UNCERTAIN = -1, EXO_LD16_SD_BUSY = 0, EXO_LD16_SD_RETIRED = 1
};

static inline int exo_ld16_sd_exclusive_window(void)
{
    return exo_usb_phy_available(&exo_usb_gadget_session) &&
        linux_direct14_lab_ownership_allowed(
        exo_usb_gadget_session.owner == EXO_USB_NONE,
        exo_usb_gadget_session.phase == EXO_USB_IDLE,
        usb_device_dma_is_quiesced(), nyx_payload_chainloader_is_inactive()) &&
        !usb_device_gadget_ums_is_active() && !ram_disk_is_active() && emmc_is_quiesced();
}

/* Only in a serialized window after a confirmed unmount. Never use
 * sd_end_checked to remove somebody else's volume registration. */
static inline int exo_ld16_stop_unmounted_sd(void)
{
    return exo_ld16_sd_exclusive_window() && !sd_get_card_mounted() &&
        !f_volume_occupied("0:") && !sd_guard_active() && !sd_fs.open_handles &&
        !sd_end_checked() && linux_direct14_transaction_checked_quiesce(
            skr_r228_profile13_platform_storage_is_quiesced() &&
            exo_ld16_sd_exclusive_window()) > 0;
}

/* Synchronous, serialized handoff only. The asset reader must own the ticket
 * from sd_fat_begin and close every handle. No LVGL/MEAPI callbacks or
 * remounts may run across this boundary. A busy result retains the ticket.
 * On uncertainty keep the stage quarantined and do not retry or reconnect.
 * This helper never claims a foreign mount or shuts down eMMC or a RAM disk.
 * Neither successful storage retirement nor a historical USB sample proves
 * memory ownership. A fresh board preflight is still required. */
static inline enum exo_ld16_sd_end exo_ld16_finish_sd(struct exo_ld16_sd_stage *stage)
{
    if (!stage || stage->quarantined) return EXO_LD16_SD_UNCERTAIN;
    if (!stage->ticket.generation || !exo_ld16_sd_exclusive_window())
        return EXO_LD16_SD_BUSY;
    if (!sd_fat_current(&stage->ticket)) goto uncertain;
    if (sd_fs.open_handles) return EXO_LD16_SD_BUSY;
    if (linux_direct14_transaction_checked_unmount(!sd_fat_end(&stage->ticket)) < 0)
        goto uncertain;
    stage->ticket.generation = 0;
    if (!exo_ld16_stop_unmounted_sd())
        goto uncertain;
    return EXO_LD16_SD_RETIRED;
uncertain:
    stage->quarantined = 1;
    return EXO_LD16_SD_UNCERTAIN;
}
#endif
