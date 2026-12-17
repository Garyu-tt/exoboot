/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_TEST_LD16_PREFLIGHT_FIXTURE_H
#define EXO_TEST_LD16_PREFLIGHT_FIXTURE_H
#include "../exoboot/remote/linux_direct16_preflight.h"
#include <assert.h>

/* Synthetic BDK observations for stand-alone host tests only. The lifetime
 * test links ramdisk.c for its actual driver pins and RAM disk predicates. */
static const struct exo_ld16_mc_snapshot empty = {
    .present = EXO_LD16_MC_COMPLETE, .chip = GP_HIDREV_MAJOR_T210B01, .emem_cfg = 4096
};
static unsigned busy, seen;
struct exo_usb_session exo_usb_gadget_session;
static bool chain_active;
bool nyx_payload_chainloader_is_inactive(void) { return !chain_active; }
bool sd_is_quiesced(void) { seen |= 2; return !(busy & 2); }
bool emmc_is_quiesced(void) { seen |= 4; return !(busy & 4); }
bool usb_device_gadget_ums_is_active(void) { seen |= 8; return (busy & 8) != 0; }
bool usb_device_dma_is_quiesced(void) { seen |= 16; return !(busy & 16); }
int sd_end_checked(void) { assert(0); return 1; }
int emmc_end_checked(void) { assert(0); return 1; }
#endif
