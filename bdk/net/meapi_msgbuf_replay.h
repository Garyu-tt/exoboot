/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_MSGBUF_REPLAY_H
#define EXO_MEAPI_MSGBUF_REPLAY_H
#include "meapi_fullmac_event.h"
/* Immutable host-memory replay subset of BCM4356 MSGBUF completions.
 * Layouts from pinned Windows-for-Switch-Drivers bcm.c SwWifiMsg,
 * SwWifiRxComplete and SwWifiTxStatus. No DMA, MMIO, firmware commands,
 * hardware index publication or automatic buffer reposting.
 * Caller supplies captured ownership and generation independently. */
enum mr_ring { MR_CONTROL,MR_TX,MR_RX };
enum mr_kind { MR_RESPONSE,MR_EVENT,MR_SENT,MR_RECEIVED };
enum mr_result { MR_OK,MR_EMPTY,MR_STALE,MR_BAD,MR_FAULT };
#define MR_SLOTS 32u
struct mr_completion {
    enum mr_kind kind;
    uint32_t id;
    unsigned status,offset,length;
};
struct mr_slot {
    uint32_t id;
    enum mr_kind kind;
    const uint8_t *bytes;
    size_t size;
    unsigned active;
};
struct mr_replay {
    uint64_t generation;
    unsigned fault;
    struct mr_slot slot[MR_SLOTS];
};
static inline unsigned mr_stride(enum mr_ring ring)
{return ring==MR_CONTROL?24:ring==MR_TX?16:ring==MR_RX?32:0;}
static inline int mr_decode(enum mr_ring ring,const uint8_t *p,size_t n,
    unsigned rx_offset,struct mr_completion *out)
{
    if(!p||!out||!mr_stride(ring)||n!=mr_stride(ring)||rx_offset>8192)return 0;
    struct mr_completion c={.id=fe_le32(p+4)};
    if(ring==MR_CONTROL&&(p[0]==0x0c||p[0]==0x0e)){
        c.kind=p[0]==0x0c?MR_RESPONSE:MR_EVENT;
        c.status=fe_le16(p+8);c.length=fe_le16(p+12);
        c.offset=c.kind==MR_EVENT?rx_offset:0;
        if(c.kind==MR_EVENT&&(c.status||c.length<FE_HEADER))return 0;
        if(c.length>8192||c.offset>8192-c.length)return 0;
    }else if(ring==MR_TX&&p[0]==0x10){
        c.kind=MR_SENT;c.status=fe_le16(p+14);
    }else if(ring==MR_RX&&p[0]==0x12){
        c.kind=MR_RECEIVED;c.status=fe_le16(p+8);
        c.length=fe_le16(p+14);c.offset=fe_le16(p+16);
        if(!c.offset)c.offset=rx_offset;
        if(c.status||c.length<14||c.length>1514||c.offset>2048-c.length)return 0;
    }else return 0;
    *out=c;return 1;
}
/* A replay slot is consumed once per generation. Retain its identity even
 * after retirement, so duplicate captures cannot be mistaken for a new post.
 * This is intentionally not a live firmware buffer allocator. */
static inline int mr_begin(struct mr_replay *r,uint64_t generation)
{
    if(!r||r->generation||!generation)return 0;
    *r=(struct mr_replay){.generation=generation};return 1;
}
static inline int mr_expect(struct mr_replay *r,uint64_t generation,
    enum mr_kind kind,uint32_t id,const uint8_t *bytes,size_t size)
{
    if(!r||r->fault||!generation||generation!=r->generation||
       (unsigned)kind>MR_RECEIVED)return 0;
    size_t limit=kind==MR_RECEIVED?2048:8192;
    if(kind==MR_SENT?(bytes||size):(!bytes||!size||size>limit))return 0;
    unsigned free_slot=MR_SLOTS;
    for(unsigned i=0;i<MR_SLOTS;i++){
        const struct mr_slot *s=&r->slot[i];
        if(s->active&&s->id==id&&s->kind==kind)return 0;
        if(!s->active&&free_slot==MR_SLOTS)free_slot=i;
    }
    if(free_slot==MR_SLOTS)return 0;
    r->slot[free_slot]=(struct mr_slot){.id=id,.kind=kind,.bytes=bytes,.size=size,.active=1};
    return 1;
}
typedef void (*mr_consumer)(void *,const struct mr_completion *,const uint8_t *,size_t);
static inline enum mr_result mr_consume(struct mr_replay *r,uint64_t generation,
    enum mr_ring ring,const uint8_t *item,size_t n,unsigned rx_offset,
    mr_consumer consume,void *ctx)
{
    if(!r||!generation||generation!=r->generation)return MR_STALE;
    if(r->fault)return MR_FAULT;
    if(!consume)return MR_BAD;
    struct mr_completion c;
    if(!mr_decode(ring,item,n,rx_offset,&c)){r->fault=1;return MR_BAD;}
    for(unsigned i=0;i<MR_SLOTS;i++){
        struct mr_slot *s=&r->slot[i];
        if(s->active!=1||s->kind!=c.kind||s->id!=c.id)continue;
        if(c.offset>s->size||c.length>s->size-c.offset){r->fault=1;return MR_BAD;}
        const uint8_t *data=s->bytes?s->bytes+c.offset:NULL;
        s->active=2;s->bytes=NULL;s->size=0;
        /* Synchronous consumer, no retention or reentry. */
        consume(ctx,&c,data,c.length);
        return MR_OK;
    }
    r->fault=1;return MR_BAD;
}
/* Ring view is an immutable bounded capture, not a device-owned ring.
 * Indices are modulo depth, one entry reserved. Stop at first bad item;
 * cursor reports exactly the successfully retired prefix. */
static inline enum mr_result mr_drain(struct mr_replay *r,uint64_t generation,
    enum mr_ring ring,const uint8_t *capture,size_t size,unsigned depth,
    unsigned *read,unsigned write,unsigned prefix,unsigned rx_offset,
    mr_consumer consume,void *ctx)
{
    if(!r||!generation||generation!=r->generation)return MR_STALE;
    if(r->fault)return MR_FAULT;
    unsigned stride=mr_stride(ring);
    if(!capture||!read||!consume||!stride||depth<2||depth>1024||
       *read>=depth||write>=depth||prefix>stride||size!=(size_t)depth*(stride+prefix))
        return MR_BAD;
    if(*read==write)return MR_EMPTY;
    while(*read!=write){
        enum mr_result result=mr_consume(r,generation,ring,
            capture+(size_t)*read*(stride+prefix)+prefix,stride,rx_offset,consume,ctx);
        if(result!=MR_OK)return result;
        *read=(*read+1)%depth;
    }
    return MR_OK;
}
#endif
