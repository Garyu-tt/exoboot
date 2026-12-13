/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_FAN_TELEMETRY_H
#define EXO_FAN_TELEMETRY_H
#include <stdint.h>

/* Two rising edges per revolution, as in the existing tachometer driver.
 * A long polling gap invalidates the window rather than undercounting silently.
 * Polling is observational: no GPIO interrupt, clock or fan policy changes. */
#define EXO_FAN_MAX_GAP_US 500u
#define EXO_FAN_WINDOW_US 2000000u
struct exo_fan_tach {
    uint32_t start, last, edges, rpm, completed;
    int active, high, valid;
};
static inline void exo_fan_tach_reset(struct exo_fan_tach *s)
{
    s->active = s->valid = 0;
}
static inline void exo_fan_tach_poll(struct exo_fan_tach *s, uint32_t now, int high)
{
    uint32_t gap = now - s->last;
    if (!s->active || gap > EXO_FAN_MAX_GAP_US) {
        s->start = now;
        s->edges = 0;
        s->active = 1;
        s->valid = 0;
    } else {
        if (high && !s->high) ++s->edges;
        uint32_t elapsed = now - s->start;
        if (elapsed >= EXO_FAN_WINDOW_US) {
            s->rpm = (uint32_t)((uint64_t)s->edges * 30000000u / elapsed);
            s->completed = now;
            s->valid = 1;
            s->start = now;
            s->edges = 0;
        }
    }
    s->last = now;
    s->high = high;
}
static inline int exo_fan_tach_read(const struct exo_fan_tach *s, uint32_t now, uint32_t *rpm)
{
    if (!s->valid || now - s->last > EXO_FAN_MAX_GAP_US ||
        now - s->completed > EXO_FAN_WINDOW_US + EXO_FAN_MAX_GAP_US)
        return 0;
    *rpm = s->rpm;
    return 1;
}
#endif
