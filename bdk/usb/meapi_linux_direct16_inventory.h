/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_LD16_INVENTORY_H
#define EXO_MEAPI_LD16_INVENTORY_H

#include "../../exoboot/core/linux_direct16_reservations.h"
#include "../../exoboot/remote/usb_command.h"
#include "../mem/mc_t210.h"
#include <string.h>

enum { EXO_LD16_INVENTORY_VERSION = 1,
       EXO_LD16_INVENTORY_BYTES = (6 + 4 * EXO_LD16_MC_REGIONS) * 4,
       EXO_LD16_OBSERVATION_VERSION = 2,
       EXO_LD16_OBSERVATION_BYTES = EXO_LD16_INVENTORY_BYTES + 8,
       EXO_LD16_BUSY_RAMDISK = 1u, EXO_LD16_BUSY_SD = 2u, EXO_LD16_BUSY_EMMC = 4u,
       EXO_LD16_BUSY_UMS = 8u, EXO_LD16_BUSY_USB_DMA = 16u,
       EXO_LD16_BUSY_KNOWN = 31u };
typedef int (*exo_ld16_sample_mc)(uint32_t, uint32_t *);
typedef uint32_t (*exo_ld16_sample_busy)(void);

/* No host-selected register, address or count. Only the memory controller
 * geometry is sampled. Do not read data in any of the listed intervals. */
static inline int exo_ld16_sample_geometry(uint32_t chip, exo_ld16_sample_mc sample,
                                           struct exo_ld16_mc_snapshot *s)
{
#define LD16_GENERAL(n) {MC_SECURITY_CARVEOUT##n##_BOM, MC_SECURITY_CARVEOUT##n##_BOM_HI, \
                         MC_SECURITY_CARVEOUT##n##_SIZE_128KB}
    static const uint16_t offsets[][3] = {
        {MC_VIDEO_PROTECT_BOM, MC_VIDEO_PROTECT_BOM_ADR_HI, MC_VIDEO_PROTECT_SIZE_MB},
        {MC_SEC_CARVEOUT_BOM, MC_SEC_CARVEOUT_ADR_HI, MC_SEC_CARVEOUT_SIZE_MB},
        {MC_MTS_CARVEOUT_BOM, MC_MTS_CARVEOUT_ADR_HI, MC_MTS_CARVEOUT_SIZE_MB},
        LD16_GENERAL(1), LD16_GENERAL(2), LD16_GENERAL(3), LD16_GENERAL(4), LD16_GENERAL(5)
    };
#undef LD16_GENERAL
    _Static_assert(sizeof offsets / sizeof *offsets == EXO_LD16_MC_REGIONS, "region order");
    s->chip = chip;
    if (!sample(MC_EMEM_CFG, &s->emem_cfg)) return 0;
    for (unsigned i = 0; i < EXO_LD16_MC_REGIONS; ++i) {
        struct exo_ld16_mc_range *r = &s->region[i];
        if (!sample(offsets[i][0], &r->base_lo) || !sample(offsets[i][1], &r->base_hi) ||
            !sample(offsets[i][2], &r->size_units)) return 0;
    }
    s->present = EXO_LD16_MC_COMPLETE;
    return 1;
}

/* Two identical samples avoid publishing a torn update. This snapshot
 * cannot establish visibility of masked registers or continued ownership. */
static inline size_t exo_ld16_inventory_version(uint32_t chip, uint32_t device_ms,
    uint32_t version, exo_ld16_sample_mc sample, exo_ld16_sample_busy sample_busy,
    uint8_t *out, size_t cap)
{
    struct exo_ld16_mc_snapshot first = {0}, second = {0};
    struct exo_ld16_reservations checked;
    const int observe = version == EXO_LD16_OBSERVATION_VERSION;
    const size_t bytes = observe ? EXO_LD16_OBSERVATION_BYTES : EXO_LD16_INVENTORY_BYTES;
    if (chip != GP_HIDREV_MAJOR_T210B01 || !sample || !out || cap < bytes ||
        (observe ? !sample_busy : version != EXO_LD16_INVENTORY_VERSION))
        return 0;
    const uint32_t before = observe ? sample_busy() : 0;
    if ((before & ~(uint32_t)EXO_LD16_BUSY_KNOWN) ||
        !exo_ld16_sample_geometry(chip, sample, &first) ||
        !exo_ld16_sample_geometry(chip, sample, &second) ||
        memcmp(&first, &second, sizeof first) ||
        (observe && before != sample_busy()) ||
        exo_ld16_decode_reservations(&first, &checked) != EXO_LD16_MATCH)
        return 0;

    exo_cmd_put(out, version);
    exo_cmd_put(out + 4, chip);
    exo_cmd_put(out + 8, device_ms);
    exo_cmd_put(out + 12, first.emem_cfg);
    exo_cmd_put(out + 16, EXO_LD16_MC_REGIONS);
    exo_cmd_put(out + 20, 0);
    unsigned next = 0;
    uint32_t bases = 0;
    for (unsigned i = 0; i < EXO_LD16_MC_REGIONS; ++i) {
        uint8_t *slot = out + 24 + i * 16;
        if (first.region[i].base_lo || first.region[i].base_hi) bases |= UINT32_C(1) << i;
        if (!first.region[i].size_units) {
            memset(slot, 0, 16);
            continue;
        }
        const struct skr_r228_profile13_physical_span *s = &checked.active[next++];
        exo_cmd_put(slot, (uint32_t)s->begin);
        exo_cmd_put(slot + 4, (uint32_t)(s->begin >> 32));
        exo_cmd_put(slot + 8, (uint32_t)s->end);
        exo_cmd_put(slot + 12, (uint32_t)(s->end >> 32));
    }
    /* A disabled range may retain a base. Publish just its presence, never
     * an address for a disabled range. Neither mask is an ownership grant. */
    if (observe) {
        exo_cmd_put(out + EXO_LD16_INVENTORY_BYTES, bases);
        exo_cmd_put(out + EXO_LD16_INVENTORY_BYTES + 4, before);
    }
    return bytes;
}

static inline size_t exo_ld16_inventory(uint32_t chip, uint32_t device_ms,
                                       exo_ld16_sample_mc sample, uint8_t *out, size_t cap)
{
    return exo_ld16_inventory_version(chip, device_ms, EXO_LD16_INVENTORY_VERSION,
                                     sample, NULL, out, cap);
}

#endif
