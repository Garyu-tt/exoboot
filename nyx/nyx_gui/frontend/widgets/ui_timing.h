/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_UI_TIMING_H
#define EXO_UI_TIMING_H
#include <stdint.h>
#define EXO_UI_BUDGET_US 16667u
#define EXO_UI_TIMING_SAMPLES 128u
/* Rolling software work samples, not physical scanout or input latency.
 * No allocation, sorting, or histogram traversal on the render hot path. */
struct exo_ui_timing {
    uint32_t work_us[EXO_UI_TIMING_SAMPLES];
    uint32_t next, count, over_budget, max_us;
};
static inline void exo_ui_timing_record(struct exo_ui_timing *s, uint32_t render_ms, uint32_t present_us)
{
    uint64_t wide = (uint64_t)render_ms * 1000u + present_us;
    uint32_t work = wide > UINT32_MAX ? UINT32_MAX : (uint32_t)wide;
    if (s->count == EXO_UI_TIMING_SAMPLES) {
        if (s->work_us[s->next] > EXO_UI_BUDGET_US) --s->over_budget;
    } else ++s->count;
    s->work_us[s->next] = work;
    s->next = (s->next + 1u) % EXO_UI_TIMING_SAMPLES;
    if (work > EXO_UI_BUDGET_US) ++s->over_budget;
    if (work > s->max_us) s->max_us = work; /* lifetime maximum */
}
struct exo_ui_poll_timing { uint32_t last_us, gap_us, max_gap_us, count; };
static inline void exo_ui_poll_record(struct exo_ui_poll_timing *s, uint32_t now)
{
    if (s->count) {
        s->gap_us = now - s->last_us;
        if (s->gap_us > s->max_gap_us) s->max_gap_us = s->gap_us;
    }
    s->last_us = now;
    if (s->count != UINT32_MAX) ++s->count;
}
#endif
