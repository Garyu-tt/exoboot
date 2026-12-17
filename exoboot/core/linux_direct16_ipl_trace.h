/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_LINUX_DIRECT16_IPL_TRACE_H
#define EXO_LINUX_DIRECT16_IPL_TRACE_H

#include "nyx_ab.h"

/* A passive observation, never an authorization to use the CPU or RAM.
 * 16 little-endian words in rsdv0[192..255]. Only the three rail bits
 * survive sampling. The first byte of the magic is published last. */
enum {
    EXO_LD16_IPL_OFFSET = 192, EXO_LD16_IPL_BYTES = 64,
    EXO_LD16_IPL_MAGIC = 0x314c5049, EXO_LD16_IPL_VERSION = 1, /* IPL1 */
    EXO_LD16_IPL_PHASES = 4
};
_Static_assert(AB_HANDOFF_OFFSET + sizeof(struct ab_state) <= EXO_LD16_IPL_OFFSET &&
               AB_RUNTIME_OFFSET < EXO_LD16_IPL_OFFSET, "separate IPL trace");

struct exo_ld16_ipl_samples {
    uint32_t count, pair[EXO_LD16_IPL_PHASES][2];
};

static inline uint32_t exo_ld16_ipl_mask(uint32_t status)
{
    return (status & 1u) | (((status >> 15) & 1u) << 1) | (((status >> 14) & 1u) << 2);
}

static inline void exo_ld16_ipl_sample(struct exo_ld16_ipl_samples *s,
    unsigned phase, uint32_t first, uint32_t second)
{
    if (phase >= EXO_LD16_IPL_PHASES || phase != s->count ||
        first == UINT32_MAX || first != second) {
        s->count = UINT32_MAX;
        return;
    }
    s->pair[phase][0] = exo_ld16_ipl_mask(first);
    s->pair[phase][1] = exo_ld16_ipl_mask(second);
    ++s->count;
}

static inline int exo_ld16_ipl_trial(const struct ab_state *ab, uint32_t marker)
{
    return ab_trial_running(ab, marker) && ab->good == 0 && ab->trial == 1 &&
           ab->tries == 1 && ab->seq <= UINT32_MAX - 2u;
}

/* Same FNV-1a integrity check as the A/B journal, over words 0..14. */
static inline uint32_t exo_ld16_ipl_checksum(const uint32_t *words)
{
    uint32_t hash = 2166136261u;
    for (unsigned i = 0; i < 15; ++i)
        for (unsigned n = 0; n < 32; n += 8)
            hash = (hash ^ (uint8_t)(words[i] >> n)) * 16777619u;
    return hash;
}

static inline int exo_ld16_ipl_publish(volatile uint8_t *rsdv0,
    const struct ab_state *ab, uint32_t marker, const struct exo_ld16_ipl_samples *s)
{
    if (!rsdv0 || !exo_ld16_ipl_trial(ab, marker)) return 0;
    volatile uint8_t *p = rsdv0 + EXO_LD16_IPL_OFFSET;
    p[0] = 0;
    if (!s || s->count != EXO_LD16_IPL_PHASES) return 0;
    uint32_t w[16] = {EXO_LD16_IPL_MAGIC, EXO_LD16_IPL_VERSION, EXO_LD16_IPL_BYTES,
                      ab->seq, ab->checksum, marker, s->count};
    for (unsigned i = 0; i < EXO_LD16_IPL_PHASES; ++i) {
        if (s->pair[i][0] > 7 || s->pair[i][0] != s->pair[i][1]) return 0;
        w[7 + 2*i] = s->pair[i][0];
        w[8 + 2*i] = s->pair[i][1];
    }
    w[15] = exo_ld16_ipl_checksum(w);
    for (unsigned i = 1; i < EXO_LD16_IPL_BYTES; ++i)
        p[i] = (uint8_t)(w[i / 4] >> (8 * (i % 4)));
    p[0] = (uint8_t)w[0];
    return 1;
}

static inline int exo_ld16_ipl_read(const volatile uint8_t *rsdv0,
    const struct ab_state *ab, uint32_t marker, uint32_t rails[4])
{
    if (!rsdv0 || !rails || !exo_ld16_ipl_trial(ab, marker)) return 0;
    const volatile uint8_t *p = rsdv0 + EXO_LD16_IPL_OFFSET;
    uint32_t w[16] = {0};
    for (unsigned i = 0; i < EXO_LD16_IPL_BYTES; ++i)
        w[i / 4] |= (uint32_t)p[i] << (8 * (i % 4));
    if (w[0] != EXO_LD16_IPL_MAGIC || w[1] != EXO_LD16_IPL_VERSION ||
        w[2] != EXO_LD16_IPL_BYTES || w[3] != ab->seq || w[4] != ab->checksum ||
        w[5] != marker || w[6] != EXO_LD16_IPL_PHASES ||
        w[15] != exo_ld16_ipl_checksum(w) || p[0] != (uint8_t)w[0]) return 0;
    for (unsigned i = 0; i < EXO_LD16_IPL_PHASES; ++i)
        if (w[7 + 2*i] > 7 || w[7 + 2*i] != w[8 + 2*i]) return 0;
    for (unsigned i = 0; i < EXO_LD16_IPL_PHASES; ++i)
        rails[i] = w[7 + 2*i];
    return 1;
}
#endif
