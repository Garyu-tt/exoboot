/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef ZEPHYR_CHORD_H
#define ZEPHYR_CHORD_H
#include <stdint.h>
#define ZEPHYR_WINDOW_MS 150u
enum z_event { Z_NONE, Z_CAPTURE, Z_TOGGLE };
enum z_state { Z_REARM, Z_IDLE, Z_PENDING, Z_HELD, Z_LOCKED };
struct z_chord { enum z_state state; uint32_t start; };
/* A valid local sample is required, and both buttons must be released
 * after a disconnect. One event per gesture. */
static inline enum z_event z_step(struct z_chord *s, int local,
    int cap, int home, uint32_t now)
{
    if (!local) { s->state = Z_REARM; return Z_NONE; }
    if (s->state == Z_REARM || s->state == Z_LOCKED) {
        if (!cap && !home) s->state = Z_IDLE;
        return Z_NONE;
    }
    if (s->state == Z_IDLE) {
        if (cap && home) { s->state = Z_LOCKED; return Z_TOGGLE; }
        if (cap) { s->state = Z_PENDING; s->start = now; }
        return Z_NONE;
    }
    if (s->state == Z_PENDING) {
        if (cap && home && (uint32_t)(now - s->start) <= ZEPHYR_WINDOW_MS) {
            s->state = Z_LOCKED; return Z_TOGGLE;
        }
        if (!cap || (uint32_t)(now - s->start) > ZEPHYR_WINDOW_MS) {
            s->state = cap || home ? Z_HELD : Z_IDLE;
            return Z_CAPTURE;
        }
        return Z_NONE;
    }
    if (s->state == Z_HELD && !cap && !home) s->state = Z_IDLE;
    return Z_NONE;
}
#endif
