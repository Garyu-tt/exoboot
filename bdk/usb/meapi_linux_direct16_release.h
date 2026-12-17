/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_LD16_RELEASE_H
#define EXO_MEAPI_LD16_RELEASE_H

#include "meapi_linux_direct16_inventory.h"
#include "usb_session.h"
#include "../../bootloader/skrillex_r228_profile13_platform_ownership.h"

enum {
    EXO_LD16_RELEASE_VERSION = 3, EXO_LD16_RELEASE_BYTES = 36,
    EXO_LD16_NO_OWNER = 1u, EXO_LD16_IDLE = 2u, EXO_LD16_NO_CHAIN = 4u
};

/* Session IDs count passive USB acquisitions in this Nyx instance, not MEAPI
 * HELLOs or API invocations. Never persist a record across a boot. */
struct exo_ld16_release {
    uint32_t current, released, at_ms, first_busy, last_busy, first_flags, last_flags;
};

static inline void exo_ld16_release_begin(struct exo_ld16_release *r)
{
    if (r->current == UINT32_MAX || r->released != r->current)
        r->released = 0;
    if (r->current != UINT32_MAX)
        ++r->current;
}

/* Use exactly the five Profile13 observers, without calling any teardown op. */
static inline uint32_t exo_ld16_busy_flags(
    const struct skr_r228_profile13_platform_ownership_ops *ops)
{
    if (!skr_r228_profile13_platform_ops_valid(ops)) return UINT32_MAX;
    uint32_t busy = 0;
    if (ops->ram_disk_is_active()) busy |= EXO_LD16_BUSY_RAMDISK;
    if (!ops->sd_is_quiesced()) busy |= EXO_LD16_BUSY_SD;
    if (!ops->emmc_is_quiesced()) busy |= EXO_LD16_BUSY_EMMC;
    if (ops->usb_gadget_ums_is_active()) busy |= EXO_LD16_BUSY_UMS;
    if (!ops->usb_dma_is_quiesced()) busy |= EXO_LD16_BUSY_USB_DMA;
    return busy;
}

static inline uint32_t exo_ld16_release_flags(const struct exo_usb_session *s,
                                              int chainloader_inactive)
{
    return (s->owner == EXO_USB_NONE ? EXO_LD16_NO_OWNER : 0u) |
           (s->phase == EXO_USB_IDLE ? EXO_LD16_IDLE : 0u) |
           (chainloader_inactive == 1 ? EXO_LD16_NO_CHAIN : 0u);
}

/* Called only after the existing teardown path returns. A stop from STARTING
 * or a controller with uncertain readback cannot yield evidence. Keep a
 * stable busy result (e.g. SD mounted) as an observation, never a grant. */
static inline void exo_ld16_release_record(struct exo_ld16_release *r,
    int was_running, int released, uint32_t at_ms, exo_ld16_sample_busy sample_busy,
    exo_ld16_sample_busy sample_flags)
{
    r->released = 0;
    if (was_running != 1 || released != 1 || !r->current || r->current == UINT32_MAX ||
        !sample_busy || !sample_flags)
        return;
    const uint32_t first_flags = sample_flags(), first_busy = sample_busy();
    const uint32_t last_busy = sample_busy(), last_flags = sample_flags();
    if (first_busy != last_busy || first_flags != last_flags ||
        (first_busy & ~(uint32_t)EXO_LD16_BUSY_KNOWN) || (first_flags & ~UINT32_C(7)))
        return;
    r->first_busy = first_busy;
    r->last_busy = last_busy;
    r->first_flags = first_flags;
    r->last_flags = last_flags;
    r->at_ms = at_ms;
    r->released = r->current;
}

static inline size_t exo_ld16_release_reply(const struct exo_ld16_release *r,
    uint32_t chip, uint8_t *out, size_t cap)
{
    if (!r || !out || cap < EXO_LD16_RELEASE_BYTES || chip != GP_HIDREV_MAJOR_T210B01 ||
        !r->released || !r->current || r->current - 1 != r->released ||
        r->first_busy != r->last_busy || r->first_flags != r->last_flags ||
        (r->first_busy & ~(uint32_t)EXO_LD16_BUSY_KNOWN) || (r->first_flags & ~UINT32_C(7)))
        return 0;
    const uint32_t fields[] = {
        EXO_LD16_RELEASE_VERSION, chip, r->current, r->released, r->at_ms,
        r->first_busy, r->last_busy, r->first_flags, r->last_flags
    };
    _Static_assert(sizeof fields == EXO_LD16_RELEASE_BYTES, "release schema");
    for (unsigned i = 0; i < sizeof fields / sizeof *fields; ++i)
        exo_cmd_put(out + 4 * i, fields[i]);
    return sizeof fields;
}
#endif
