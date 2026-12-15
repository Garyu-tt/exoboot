/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_HOME_TELEMETRY_H
#define EXO_HOME_TELEMETRY_H
#include <stdint.h>
#define EXO_HOME_POINTS 60u
#define EXO_HOME_MISSING INT32_MIN
enum { EXO_HOME_TEMP, EXO_HOME_POWER, EXO_HOME_WORK, EXO_HOME_METRICS };
struct exo_home_history {
    int32_t value[EXO_HOME_POINTS][EXO_HOME_METRICS];
    unsigned next, count;
};
static inline void exo_home_push(struct exo_home_history *h, int32_t temp, int32_t power, int32_t work)
{
    h->value[h->next][0]=temp;
    h->value[h->next][1]=power;
    h->value[h->next][2]=work;
    h->next=(h->next+1u)%EXO_HOME_POINTS;
    if(h->count<EXO_HOME_POINTS) ++h->count;
}
/* Right-aligned chronological samples; unobserved slots remain gaps. */
static inline int32_t exo_home_at(const struct exo_home_history *h,unsigned slot,unsigned metric)
{
    if(slot>=EXO_HOME_POINTS || metric>=EXO_HOME_METRICS ||
       slot<EXO_HOME_POINTS-h->count) return EXO_HOME_MISSING;
    return h->value[(h->next+slot)%EXO_HOME_POINTS][metric];
}
static inline int exo_home_y(int32_t v,int32_t lo,int32_t hi,int height)
{
    if(v==EXO_HOME_MISSING || hi<=lo || height<=0) return -1;
    if(v<=lo) return height-1;
    if(v>=hi) return 0;
    return (int)(((int64_t)hi-v)*(height-1)/((int64_t)hi-lo));
}
static inline int32_t exo_home_power_mw(int mv,int ua)
{
    if(mv<2500 || mv>5000) return EXO_HOME_MISSING;
    return (int32_t)((int64_t)mv*ua/1000000);
}
#endif
