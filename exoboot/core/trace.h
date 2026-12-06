/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_TRACE_H
#define EXO_TRACE_H
#include <stdint.h>
#include <stddef.h>
enum exo_trace_stage { EXO_TRACE_START=1, EXO_TRACE_MEMORY, EXO_TRACE_STORAGE,
    EXO_TRACE_PROFILE, EXO_TRACE_HANDOFF, EXO_TRACE_GUEST, EXO_TRACE_RECOVERY };
#define EXO_TRACE_CAP 64u
#define EXO_TRACE_WIRE_HEADER 16u
#define EXO_TRACE_WIRE_RECORD 24u
struct exo_trace_record { uint64_t seq,tick; uint32_t stage,status; };
struct exo_trace {
    struct exo_trace_record records[EXO_TRACE_CAP];
    uint64_t next;
    unsigned cursor,count;
};
/* Single writer, caller serializes readers/export. Zero initialize before use.
 * No pointers, free-form strings, allocation, persistent RAM or MMIO access. */
static inline int exo_trace_valid(const struct exo_trace *t)
{
    return t && t->cursor<EXO_TRACE_CAP && t->count<=EXO_TRACE_CAP &&
        t->next>=t->count;
}
static inline int exo_trace_append(struct exo_trace *t,uint64_t tick,
    uint32_t stage,uint32_t status)
{
    if (!exo_trace_valid(t) || t->next==UINT64_MAX ||
        stage<EXO_TRACE_START || stage>EXO_TRACE_RECOVERY) return -1;
    t->records[t->cursor]=(struct exo_trace_record){t->next++,tick,stage,status};
    t->cursor=(t->cursor+1)%EXO_TRACE_CAP;
    if(t->count<EXO_TRACE_CAP) t->count++;
    return 0;
}
static inline const struct exo_trace_record *exo_trace_at(const struct exo_trace *t,unsigned i)
{
    if (!exo_trace_valid(t) || i>=t->count) return NULL;
    return &t->records[(t->cursor+EXO_TRACE_CAP-t->count+i)%EXO_TRACE_CAP];
}
static inline void exo_trace_le(unsigned char *p,uint64_t v,unsigned n)
{ for(unsigned i=0;i<n;i++){p[i]=(unsigned char)v;v>>=8;} }
/* V1: "EXTR", u32 version, u32 record count, u32 record bytes.
 * Then oldest-first records: u64 sequence, u64 tick, u32 stage, u32 status.
 * Returns required length on success, zero on failure; no partial output. */
static inline size_t exo_trace_export(const struct exo_trace *t,void *dst,size_t capacity)
{
    if (!exo_trace_valid(t) || !dst) return 0;
    size_t bytes=EXO_TRACE_WIRE_HEADER+t->count*EXO_TRACE_WIRE_RECORD;
    if(capacity<bytes)return 0;
    unsigned char *p=dst;
    p[0]='E';p[1]='X';p[2]='T';p[3]='R';
    exo_trace_le(p+4,1,4);exo_trace_le(p+8,t->count,4);
    exo_trace_le(p+12,EXO_TRACE_WIRE_RECORD,4);
    for(unsigned i=0;i<t->count;i++){
        const struct exo_trace_record *q=exo_trace_at(t,i);
        unsigned char *a=p+EXO_TRACE_WIRE_HEADER+i*EXO_TRACE_WIRE_RECORD;
        exo_trace_le(a,q->seq,8);exo_trace_le(a+8,q->tick,8);
        exo_trace_le(a+16,q->stage,4);exo_trace_le(a+20,q->status,4);
    }
    return bytes;
}
#endif
