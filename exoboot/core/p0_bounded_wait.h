/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_BOUNDED_WAIT_H
#define EXOBOOT_P0_BOUNDED_WAIT_H
#include <stdint.h>

enum exo_p0_sample { EXO_P0_SAMPLE_BUSY, EXO_P0_SAMPLE_READY, EXO_P0_SAMPLE_UNREADABLE };
enum exo_p0_wait_result {
    EXO_P0_WAIT_READY, EXO_P0_WAIT_INVALID, EXO_P0_WAIT_DEADLINE,
    EXO_P0_WAIT_READ_FAULT, EXO_P0_WAIT_CLOCK_FAULT, EXO_P0_WAIT_POLL_LIMIT
};
typedef uint32_t (*exo_p0_wait_clock)(void *context);
typedef enum exo_p0_sample (*exo_p0_wait_read)(void *context);

/* Bound returning callbacks by both elapsed ticks and number of readings.
 * Assume less than half a counter period between observations. Completion
 * read at or after the deadline is not accepted. A stopped timer still
 * terminates on the poll cap. No start, reset, ownership or cleanup. */
static inline enum exo_p0_wait_result exo_p0_wait_bounded(exo_p0_wait_clock tick,
    exo_p0_wait_read sample, void *context, uint32_t budget, uint32_t polls)
{
    const uint32_t half = UINT32_C(0x80000000);
    if (!tick || !sample || !budget || budget >= half || !polls || polls > UINT32_C(1048576))
        return EXO_P0_WAIT_INVALID;
    uint32_t start = tick(context), last = start;
    for (uint32_t i = 0; i < polls; ++i) {
        uint32_t now = tick(context);
        if ((uint32_t)(now - last) >= half)
            return EXO_P0_WAIT_CLOCK_FAULT;
        if ((uint32_t)(now - start) >= budget)
            return EXO_P0_WAIT_DEADLINE;
        last = now;
        enum exo_p0_sample s = sample(context);
        now = tick(context);
        if ((uint32_t)(now - last) >= half)
            return EXO_P0_WAIT_CLOCK_FAULT;
        if ((uint32_t)(now - start) >= budget)
            return EXO_P0_WAIT_DEADLINE;
        if (s == EXO_P0_SAMPLE_READY)
            return EXO_P0_WAIT_READY;
        if (s != EXO_P0_SAMPLE_BUSY)
            return EXO_P0_WAIT_READ_FAULT;
        last = now;
    }
    return EXO_P0_WAIT_POLL_LIMIT;
}
#endif
