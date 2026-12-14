/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_LD15_TIMING_H
#define EXO_LD15_TIMING_H
#include "linux_direct15_profile.h"
#define LD15_TIMING_OFFSET 0x600u
#define LD15_TIMING_WORDS 25u
#define LD15_TIMING_MAGIC UINT32_C(0x31544c53)
static inline uint64_t ld15_timing_u64(const uint32_t *p,unsigned i)
{
    return (uint64_t)p[i]|((uint64_t)p[i+1]<<32);
}
/* Validate against the already accepted terminal report and counters.
 * Raw ticks include instrumentation cost. No claim of total CPU utilization. */
static inline int ld15_timing_valid(const uint32_t *p,const uint32_t *report,const uint32_t *profile)
{
    if(!p||!report||!profile||!ld15_profile_valid(profile,LD15_PROFILE_WORDS,report,LINUX_DIRECT14_SNAPSHOT_WORDS)||
       p[0]!=LD15_TIMING_MAGIC||p[1]!=1||p[2]!=25||p[3]!=report[15]||
       p[4]!=report[86]||!p[5]||p[6]||p[7]||linux_direct14_crc32c(p,24)!=p[24])return 0;
    uint64_t total=0;
    for(unsigned i=0;i<4;i++){
        uint64_t ticks=ld15_timing_u64(p,8+4*i),samples=ld15_timing_u64(p,10+4*i);
        if((!samples&&ticks)||ticks>UINT64_MAX-total)return 0;
        total+=ticks;
    }
    uint64_t full=ld15_profile_counter(profile,9),shorts=ld15_profile_counter(profile,10);
    if(full>UINT64_MAX-shorts||ld15_timing_u64(p,18)!=full+shorts||
       ld15_timing_u64(p,14)<ld15_profile_counter(profile,6)||
       ld15_timing_u64(p,22)<ld15_profile_counter(profile,2))return 0;
    return 1;
}
#endif
