/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_LD15_LIVE_COLLECTOR_H
#define EXO_LD15_LIVE_COLLECTOR_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "linux_direct14.h"
#define LD15_LIVE_OFFSET 0x500u
#define LD15_LIVE_WORDS 44u
#define LD15_LIVE_CAPACITY 32u
#define LD15_LIVE_PERIOD_MS 250u
struct ld15_live_ring {
    uint32_t records[LD15_LIVE_CAPACITY][LD15_LIVE_WORDS];
    uint32_t next,count,last_ms,attempts,rejected,duplicates,overwritten;
};
static inline uint64_t ld15_live_u64(const uint32_t *p,unsigned i)
{
    return (uint64_t)p[i]|((uint64_t)p[i+1]<<32);
}
static inline int ld15_live_valid(const uint32_t *p)
{
    if(!p[0]||(p[0]&1u)||p[1]!=0x3156504cu||p[2]!=1||p[3]!=44||
       p[4]!=1||!p[7]||p[8]!=0x31504653u||p[9]!=1||p[10]!=136||
       p[11]||p[42]||linux_direct14_crc32c(p,43)!=p[43])return 0;
    uint64_t v[15];
    for(unsigned i=0;i<15;i++)v[i]=ld15_live_u64(p,12+2*i);
    if(!v[0]||v[3]>v[4]||v[6]>v[5]||v[8]>v[5]||
       v[4]>UINT64_MAX-v[5]||v[9]>UINT64_MAX-v[10]||
       v[2]>v[4]+v[5]||v[9]+v[10]>v[4]+v[5]||
       v[6]>UINT64_MAX/65536u||v[7]>v[6]*65536u||
       v[11]>v[13]||v[13]>128||v[12]<v[11]||v[12]>v[11]*65536u||
       v[14]<v[13]||v[14]>v[13]*65536u||v[12]>v[14])return 0;
    return 1;
}
static inline const uint32_t *ld15_live_at(const struct ld15_live_ring *r,unsigned index)
{
    if(!r||index>=r->count)return NULL;
    return r->records[(r->next+LD15_LIVE_CAPACITY-r->count+index)%LD15_LIVE_CAPACITY];
}
/* Caller clears ring at each job and establishes cache visibility twice.
 * Return 1 accepted, 0 unchanged, -1 rejected. No hardware operations. */
static inline int ld15_live_push(struct ld15_live_ring *r,const uint32_t *a,const uint32_t *b)
{
    if(!r||!a||!b)return -1;
    if(memcmp(a,b,LD15_LIVE_WORDS*4u)||!ld15_live_valid(a))goto reject;
    const uint32_t *prev=r->count?ld15_live_at(r,r->count-1):NULL;
    if(prev){
        if(!memcmp(prev,a,LD15_LIVE_WORDS*4u)){++r->duplicates;return 0;}
        if(a[0]<=prev[0]||a[7]!=prev[7]||
           ld15_live_u64(a,5)<=ld15_live_u64(prev,5))goto reject;
        for(unsigned i=0;i<15;i++){
            if(i==11||i==12)continue;
            if(ld15_live_u64(a,12+2*i)<ld15_live_u64(prev,12+2*i))goto reject;
        }
    }
    memcpy(r->records[r->next],a,LD15_LIVE_WORDS*4u);
    r->next=(r->next+1)%LD15_LIVE_CAPACITY;
    if(r->count<LD15_LIVE_CAPACITY)++r->count;else ++r->overwritten;
    return 1;
reject:
    ++r->rejected;return -1;
}
static inline int ld15_live_due(struct ld15_live_ring *r,uint32_t now)
{
    if(r->attempts && (uint32_t)(now-r->last_ms)<LD15_LIVE_PERIOD_MS)return 0;
    r->last_ms=now;++r->attempts;return 1;
}
#endif
