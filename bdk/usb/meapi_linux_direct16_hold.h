/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_LD16_HOLD_H
#define EXO_MEAPI_LD16_HOLD_H
#include "meapi_linux_direct16_window.h"
#include "../storage/ld16_hold.h"

enum { LD16_HOLD_SAMPLES=64, LD16_HOLD_BYTES=48, LD16_HOLD_VERSION=7 };
struct ld16_hold {
    uint32_t ticket, samples, first_us, last_us, overlaps, se_pending, local_enabled, pages;
};
struct ld16_hold_ops {
    u32 (*now)(void);
    void (*delay)(u32 us);
    int (*idle)(void);
    int (*observe)(u32 ticket, struct ld16_window_point *sample);
};

/* A reservation belongs to one RAM driver generation. Keep it latched on
 * loss of storage exclusion. A failed auxiliary reading only invalidates
 * the diagnostic receipt. It must not force a device reset by itself. */
static inline int ld16_hold_run(struct ld16_hold *saved, const struct ld16_window *w,
    uint32_t ticket, const struct ld16_hold_ops *ops)
{
    struct ld16_hold h = { .ticket=ticket };
    if (!saved || !w || !ops || !ops->now || !ops->delay || !ops->idle ||
        !ops->observe || saved->samples || ops->idle()!=1 || !ld16_drivers_pin(ticket))
        return 0;
    int valid = w->samples==2 && w->ticket==ticket;
    for (unsigned i=0; valid && i<LD16_HOLD_SAMPLES; ++i) {
        if (i) ops->delay(1000);
        const uint32_t now=ops->now();
        if (!i) h.first_us=now;
        if (!ld16_drivers_pinned(ticket) || ops->idle()!=1) return 0;
        struct ld16_window_point p={0};
        if ((i && now-h.last_us<1000u) || now-h.first_us>500000u ||
            ops->observe(ticket,&p)!=1 || !ld16_window_point_ok(&p,1) ||
            p.overlaps>255u || p.overlaps!=w->point[1].overlaps) {
            valid=0;
            break;
        }
        h.overlaps|=p.overlaps;
        h.se_pending|=p.se_pending;
        h.local_enabled|=p.local_enabled;
        if (p.pages>h.pages) h.pages=p.pages;
        h.last_us=now;
        ++h.samples;
    }
    if (!ld16_drivers_pinned(ticket) || ops->idle()!=1 || !ld16_drivers_unpin(ticket))
        return 0;
    if (valid && h.samples==LD16_HOLD_SAMPLES) *saved=h;
    return 1;
}

static inline size_t ld16_hold_reply(const struct ld16_hold *h, const struct ld16_window *w,
    const struct ld16_sd_probe *probe, uint32_t current, uint8_t *out, size_t cap)
{
    uint8_t tmp[LD16_WINDOW_BYTES];
    if (!h || !w || !out || cap<LD16_HOLD_BYTES || ld16_drivers_blocked() ||
        h->ticket!=w->ticket || h->samples!=LD16_HOLD_SAMPLES ||
        h->last_us-h->first_us<63000u || h->last_us-h->first_us>500000u ||
        h->overlaps!=w->point[1].overlaps || h->overlaps>255u ||
        h->se_pending>1 || h->local_enabled>1 ||
        h->pages>(RAM_DISK_ADDR-SMMU_HEAP_ADDR)/4096u ||
        !ld16_window_reply(w,probe,current,tmp,sizeof tmp)) return 0;
    const uint32_t fields[]={LD16_HOLD_VERSION,probe->sequence,probe->session,
        h->samples,h->first_us,h->last_us,w->point[1].flags,w->point[1].busy,
        h->overlaps,h->se_pending,h->local_enabled,h->pages};
    _Static_assert(sizeof fields==LD16_HOLD_BYTES,"LD16 hold wire size");
    for (unsigned i=0;i<sizeof fields/4;++i) exo_cmd_put(out+4*i,fields[i]);
    return sizeof fields;
}
#endif
