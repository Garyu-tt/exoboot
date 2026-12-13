/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_TELEMETRY_WIRE_H
#define EXO_TELEMETRY_WIRE_H
#include <stdint.h>
#include <stddef.h>
#include "telemetry_registry.h"

/* All words are LE32. No raw C structures, pointers or padding on wire.
 * Snapshot: version, metric count, device time, then (id,time,value,state).
 * History: version,id,count,device time, then newest-first (time,value,state).
 * A single history request covers at most 32 samples; request age=32 for
 * the remainder. The anchor is the latest timestamp from the first page;
 * a changed anchor rejects the continuation instead of shifting offsets. */
#define EXO_TM_WIRE_VERSION 1u
#define EXO_TM_WIRE_HISTORY_MAX 32u
#define EXO_TM_WIRE_V1_COUNT 9u
#define EXO_TM_WIRE_SNAPSHOT_BYTES (12u + 16u * EXO_TM_WIRE_V1_COUNT)
#define EXO_TM_WIRE_V2_COUNT 27u
#define EXO_TM_WIRE_V2_BYTES (12u + 16u * EXO_TM_WIRE_V2_COUNT)
#define EXO_TM_WIRE_V3_BYTES (12u + 16u * EXO_TM_COUNT)
_Static_assert(EXO_TM_WIRE_V3_BYTES <= 500u, "MEAPI reply capacity");
static inline void exo_tm_put32(uint8_t *p,uint32_t v)
{
    for(unsigned i=0;i<4;i++) p[i]=(uint8_t)(v>>(8*i));
}
static inline void exo_tm_wire_sample(uint8_t *p,struct exo_tm_sample s)
{
    exo_tm_put32(p,s.at_ms);
    exo_tm_put32(p+4,(uint32_t)s.value);
    exo_tm_put32(p+8,s.state);
}
static inline size_t exo_tm_wire_snapshot_version(const struct exo_tm_registry *r,
    uint32_t version,uint32_t now,uint8_t *out,size_t cap)
{
    unsigned count=version==1?EXO_TM_WIRE_V1_COUNT:version==2?EXO_TM_WIRE_V2_COUNT:version==3?EXO_TM_COUNT:0;
    size_t bytes=12u+16u*count;
    if(!r||!out||!count||cap<bytes)return 0;
    exo_tm_put32(out,version);
    exo_tm_put32(out+4,count);
    exo_tm_put32(out+8,now);
    for(unsigned i=0;i<count;i++){
        uint8_t *p=out+12+16*i;
        exo_tm_put32(p,i);
        exo_tm_wire_sample(p+4,exo_tm_read(r,i,now));
    }
    return bytes;
}
static inline size_t exo_tm_wire_snapshot(const struct exo_tm_registry *r,
    uint32_t now,uint8_t *out,size_t cap)
{
    return exo_tm_wire_snapshot_version(r,1,now,out,cap);
}
static inline size_t exo_tm_wire_history(const struct exo_tm_registry *r,
    unsigned id,unsigned age,unsigned limit,uint32_t anchor,uint32_t now,
    uint8_t *out,size_t cap)
{
    if(!r||!out||id>=EXO_TM_COUNT||age>=EXO_TM_HISTORY||!limit||
       limit>EXO_TM_WIRE_HISTORY_MAX||cap<16)return 0;
    unsigned available=r->metric[id].count;
    if(age && (age>available||exo_tm_latest(r,id).at_ms!=anchor))return 0;
    if(!age&&anchor)return 0;
    unsigned count=available-age;
    if(count>limit)count=limit;
    size_t bytes=16u+12u*count;
    if(cap<bytes)return 0;
    exo_tm_put32(out,EXO_TM_WIRE_VERSION);
    exo_tm_put32(out+4,id);
    exo_tm_put32(out+8,count);
    exo_tm_put32(out+12,now);
    for(unsigned i=0;i<count;i++)
        exo_tm_wire_sample(out+16+12*i,exo_tm_history(r,id,age+i));
    return bytes;
}
#endif
