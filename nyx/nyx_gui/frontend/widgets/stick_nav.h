/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_STICK_NAV_H
#define EXO_STICK_NAV_H
#include <stdint.h>
enum { EXO_STICK_NONE=0, EXO_STICK_DOWN=1, EXO_STICK_UP=2,
       EXO_STICK_RIGHT=4, EXO_STICK_LEFT=8 };
/* Hysteresis: enter at 480, release at 300; dominant axis only.
 * A held axis wins ties, avoiding diagonal jitter. */
static inline unsigned exo_stick_direction(int x, int y, unsigned previous)
{
    int ax=x<0?-x:x, ay=y<0?-y:y;
    if (previous==EXO_STICK_LEFT && x<=-300 && ax+120>=ay) return previous;
    if (previous==EXO_STICK_RIGHT && x>=300 && ax+120>=ay) return previous;
    if (previous==EXO_STICK_UP && y<=-300 && ay+120>=ax) return previous;
    if (previous==EXO_STICK_DOWN && y>=300 && ay+120>=ax) return previous;
    if (ax<480 && ay<480) return EXO_STICK_NONE;
    if (ax>=ay) return x<0?EXO_STICK_LEFT:EXO_STICK_RIGHT;
    return y<0?EXO_STICK_UP:EXO_STICK_DOWN;
}
static inline int exo_stick_read_step(int y)
{
    int magnitude=y<0?-y:y;
    if (magnitude<480) return 0;
    int step=4+(magnitude-480)/64;
    if (step>32) step=32;
    return y<0?-step:step;
}
static inline int exo_stick_scroll_clamp(int offset,int step,int range)
{
    if (range<=0) return 0;
    int64_t next=(int64_t)offset+step;
    return next<0?0:next>range?range:(int)next;
}
#endif
