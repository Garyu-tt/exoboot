/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_XHCI_RINGS_H
#define EXO_XHCI_RINGS_H
#include "../core/guest_memory.h"

/* Isolated single-segment command/event proof. The trusted provider
 * supplies bounded, immutable RAM mappings and serializes all access.
 * Not yet wired to CRCR, ERST, ERDP, doorbells or controller Run.
 * Only No Op and explicit unsupported-command completions. */
enum { EXO_XR_TRB_BYTES=16, EXO_XR_MAX_TRBS=256 };
enum exo_xr_result { EXO_XR_OK=0, EXO_XR_EMPTY=1, EXO_XR_FULL=2,
    EXO_XR_END=3, EXO_XR_INVALID=-1, EXO_XR_IO=-2 };
struct exo_xr {
    const struct exo_gmem *ram;
    uint64_t commands, events;
    unsigned command_count, event_count, command_index, event_index;
    unsigned command_cycle, event_cycle, pending;
};
static inline uint32_t exo_xr_le32(const unsigned char *p)
{
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|
        ((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static inline void exo_xr_put32(unsigned char *p,uint32_t v)
{for(unsigned i=0;i<4;++i)p[i]=(unsigned char)(v>>(8*i));}
static inline int exo_xr_init(struct exo_xr *r,const struct exo_gmem *ram,
    uint64_t commands,unsigned nc,unsigned cycle,uint64_t events,unsigned ne)
{
    if(!r||!commands||!events||commands%64||events%64||
       !nc||nc>EXO_XR_MAX_TRBS||ne<16||ne>EXO_XR_MAX_TRBS||cycle>1)
        return EXO_XR_INVALID;
    size_t cn=(size_t)nc*EXO_XR_TRB_BYTES,en=(size_t)ne*EXO_XR_TRB_BYTES;
    if(exo_gmem_span(ram,commands,cn,EXO_GMEM_READ)||
       exo_gmem_span(ram,events,en,EXO_GMEM_WRITE))
        return EXO_XR_INVALID;
    /* Spans above already exclude integer wrap. */
    if(commands<events+en&&events<commands+cn)return EXO_XR_INVALID;
    *r=(struct exo_xr){.ram=ram,.commands=commands,.events=events,
        .command_count=nc,.event_count=ne,.command_cycle=cycle,.event_cycle=1};
    return EXO_XR_OK;
}
/* The provider confirms consumption of n oldest event entries. No guest
 * ERDP emulation in this revision; do not infer consumption from RAM. */
static inline int exo_xr_ack(struct exo_xr *r,unsigned n)
{
    if(!r||!r->ram||!n||n>r->pending)return EXO_XR_INVALID;
    r->pending-=n;return EXO_XR_OK;
}
static inline int exo_xr_step(struct exo_xr *r)
{
    if(!r||!r->ram)return EXO_XR_INVALID;
    if(r->command_index>=r->command_count)return EXO_XR_END;
    if(r->pending>=r->event_count)return EXO_XR_FULL;
    uint64_t cp=r->commands+(uint64_t)r->command_index*16;
    uint64_t ep=r->events+(uint64_t)r->event_index*16;
    unsigned char cmd[16],ev[16]={0};
    if(exo_gmem_read(r->ram,cp,cmd,sizeof cmd))return EXO_XR_IO;
    uint32_t control=exo_xr_le32(cmd+12);
    if((control&1u)!=r->command_cycle)return EXO_XR_EMPTY;
    unsigned type=(control>>10)&63u;
    /* Link traversal is not implemented. Do not consume a Link TRB
     * as an ordinary command or follow its pointer. */
    if(type==6)return EXO_XR_INVALID;
    unsigned code=5; /* TRB Error */
    if(type==23&&!(control&~((63u<<10)|1u))&&
       !exo_xr_le32(cmd)&&!exo_xr_le32(cmd+4)&&!exo_xr_le32(cmd+8))
        code=1; /* Success: No Op */
    exo_xr_put32(ev,(uint32_t)cp);
    exo_xr_put32(ev+4,(uint32_t)(cp>>32));
    exo_xr_put32(ev+8,code<<24);
    exo_xr_put32(ev+12,(33u<<10)|r->event_cycle);
    if(exo_gmem_write(r->ram,ep,ev,sizeof ev))return EXO_XR_IO;
    /* Commit model pointers only after successful event publication. */
    ++r->command_index;++r->pending;
    if(++r->event_index==r->event_count){
        r->event_index=0;r->event_cycle^=1u;
    }
    return EXO_XR_OK;
}
#endif
