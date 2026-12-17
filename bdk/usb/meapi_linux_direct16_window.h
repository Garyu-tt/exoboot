/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_LD16_WINDOW_H
#define EXO_MEAPI_LD16_WINDOW_H

#include "meapi_linux_direct16_sd.h"

enum { LD16_WINDOW_VERSION = 3, LD16_WINDOW_BYTES = 80 };

struct ld16_window_point {
    uint32_t busy, flags, heap_span, pages, local_enabled, se_pending, held, overlaps;
};

struct ld16_window {
    struct exo_ld16_mc_snapshot mc;
    struct ld16_window_point point[2];
    uint32_t ticket, samples;
};

/* Observe a *candidate* aligned bank only as two numeric endpoints. Never
 * dereference either address. No range or lease is accepted from the host. */
static inline int ld16_window_overlap(const struct exo_ld16_mc_snapshot *mc,
                                      uint32_t *mask)
{
    struct exo_ld16_reservations r;
    const struct skr_r228_profile13_physical_span candidate = {
        UINT64_C(0x100000000), UINT64_C(0x100000000) + EXO_LD16_MIN_RAM
    };
    if (!mask || exo_ld16_decode_reservations(mc, &r) != EXO_LD16_MATCH ||
        candidate.end > r.dram_end) return 0;
    uint32_t conflicts = 0;
    unsigned slot = 0;
    for (unsigned i = 0; i < EXO_LD16_MC_REGIONS; ++i) {
        if (!mc->region[i].size_units) continue;
        if (skr_r228_profile13_spans_overlap(&candidate, &r.active[slot++]))
            conflicts |= UINT32_C(1) << i;
    }
    *mask = conflicts;
    return 1;
}

static inline int ld16_window_point_ok(const struct ld16_window_point *p, unsigned phase)
{
    return p && p->busy == (phase ? 0u : EXO_LD16_BUSY_SD) && p->flags == 7 &&
        p->heap_span && p->heap_span <= IPL_HEAP_SZ &&
        p->pages <= (RAM_DISK_ADDR - SMMU_HEAP_ADDR) / 4096u &&
        p->local_enabled <= 1 && p->se_pending <= 1 && p->held == 1;
}

/* Reject torn MC data or a ticket change. A lost observation never
 * interferes with storage retirement or the ordinary v2 receipt. */
static inline void ld16_window_record(struct ld16_window *w, unsigned phase,
    uint32_t ticket, struct ld16_window_point point,
    const struct exo_ld16_mc_snapshot *first, const struct exo_ld16_mc_snapshot *last)
{
    if (!w) return;
    if (phase > 1 || phase != w->samples || !ticket || !first || !last ||
        !ld16_window_point_ok(&point,phase) || memcmp(first,last,sizeof *first) ||
        (phase && (ticket != w->ticket || memcmp(first,&w->mc,sizeof *first))) ||
        !ld16_window_overlap(first, &point.overlaps)) {
        w->samples = UINT32_MAX;
        return;
    }
    if (!phase) { w->ticket = ticket; w->mc = *first; }
    w->point[phase] = point;
    ++w->samples;
}

/* Bind the historical samples to a successfully retired scan from the
 * immediately previous session. No DMA or memory authorization is encoded. */
static inline size_t ld16_window_reply(const struct ld16_window *w,
    const struct ld16_sd_probe *probe, uint32_t current, uint8_t *out, size_t cap)
{
    uint8_t receipt[LD16_SD_BYTES];
    uint32_t mask;
    if (!w || !out || cap < LD16_WINDOW_BYTES || w->samples != 2 || !w->ticket ||
        !probe || probe->result != LD16_SD_RETIRED ||
        !ld16_sd_report(probe,current,receipt,sizeof receipt) ||
        !ld16_window_overlap(&w->mc,&mask)) return 0;
    for (unsigned i = 0; i < 2; ++i)
        if (!ld16_window_point_ok(&w->point[i],i) || w->point[i].overlaps != mask)
            return 0;
    exo_cmd_put(out, LD16_WINDOW_VERSION);
    exo_cmd_put(out+4, probe->sequence);
    exo_cmd_put(out+8, probe->session);
    exo_cmd_put(out+12, w->mc.emem_cfg);
    for (unsigned i = 0; i < 2; ++i) {
        const struct ld16_window_point *p = w->point+i;
        const uint32_t words[] = { p->busy, p->flags, p->heap_span, p->pages,
            p->local_enabled, p->se_pending, p->held, p->overlaps };
        _Static_assert(16 + 2 * sizeof words == LD16_WINDOW_BYTES, "window schema");
        for (unsigned j = 0; j < 8; ++j)
            exo_cmd_put(out+16+32*i+4*j, words[j]);
    }
    return LD16_WINDOW_BYTES;
}
#endif
