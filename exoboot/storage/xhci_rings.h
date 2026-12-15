/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_XHCI_RINGS_H
#define EXO_XHCI_RINGS_H
#include "../core/guest_memory.h"
#include "xhci_registers.h"

/* Isolated single-segment command/event proof. The trusted provider
 * supplies bounded, immutable RAM mappings and serializes all access.
 * Not yet wired to CRCR, ERST, ERDP, doorbells or controller Run.
 * Optional isolated slot model: no guest output-context publication. */
enum { EXO_XR_TRB_BYTES=16, EXO_XR_MAX_TRBS=256 };
enum exo_xr_result { EXO_XR_OK=0, EXO_XR_EMPTY=1, EXO_XR_FULL=2,
    EXO_XR_END=3, EXO_XR_INVALID=-1, EXO_XR_IO=-2 };
enum exo_xr_slot_state { EXO_XR_SLOT_FREE, EXO_XR_SLOT_ENABLED, EXO_XR_SLOT_ADDRESSED };
struct exo_xr_slot {
    enum exo_xr_slot_state state;
    unsigned port;
    uint64_t ep0_dequeue;
    unsigned ep0_cycle;
};
struct exo_xr {
    const struct exo_gmem *ram;
    uint64_t commands, events;
    unsigned command_count, event_count, command_index, event_index;
    unsigned command_cycle, event_cycle, pending;
    const struct exo_xhci_registers *regs;
    struct exo_xr_slot slots[2];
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
/* Opt-in proof only; bind a stable register model before commands begin.
 * Reset/rebind of the real controller is not wired in this revision. */
static inline int exo_xr_bind_slots(struct exo_xr *r,const struct exo_xhci_registers *regs)
{
    if(!r||!r->ram||!regs||r->regs||r->command_index||r->pending||
       !regs->config||regs->config>2)return EXO_XR_INVALID;
    r->regs=regs;return EXO_XR_OK;
}
static inline int exo_xr_overlap(uint64_t a,size_t n,uint64_t b,size_t m)
{return a<b+m&&b<a+n;}
/* Parse only the minimal direct USB2 HS input context: no hubs, streams,
 * additional endpoints or BSR. No output device context writes here.
 * Return an xHCI completion code; caller commits candidate after event. */
static inline unsigned exo_xr_address(const struct exo_xr *r,
    struct exo_xr_slot *candidate,unsigned id,uint64_t addr)
{
    unsigned char ctx[96];
    if(!addr||addr%16||exo_gmem_span(r->ram,addr,sizeof ctx,EXO_GMEM_READ)||
       exo_xr_overlap(addr,sizeof ctx,r->commands,r->command_count*16u)||
       exo_xr_overlap(addr,sizeof ctx,r->events,r->event_count*16u)||
       exo_gmem_read(r->ram,addr,ctx,sizeof ctx))return 17; /* Parameter Error */
    if(exo_xr_le32(ctx)||exo_xr_le32(ctx+4)!=3)return 17;
    for(unsigned i=8;i<32;i+=4)if(exo_xr_le32(ctx+i))return 17;
    uint32_t s0=exo_xr_le32(ctx+32),s1=exo_xr_le32(ctx+36);
    unsigned port=(s1>>16)&255u;
    if(s0!=((1u<<27)|(3u<<20))||s1!=(port<<16)||
       !port||port>EXO_XHCI_PORTS)return 17;
    for(unsigned i=40;i<64;i+=4)if(exo_xr_le32(ctx+i))return 17;
    uint32_t e1=exo_xr_le32(ctx+68);
    uint64_t dq=(uint64_t)exo_xr_le32(ctx+72)|((uint64_t)exo_xr_le32(ctx+76)<<32);
    if(exo_xr_le32(ctx+64)||e1!=((64u<<16)|(4u<<3)|(3u<<1))||
       (dq&14u)||!(dq&~UINT64_C(15))||
       (exo_xr_le32(ctx+80)!=8&&exo_xr_le32(ctx+80)!=0))return 17;
    for(unsigned i=84;i<96;i+=4)if(exo_xr_le32(ctx+i))return 17;
    uint64_t ep=dq&~UINT64_C(15);
    if(exo_gmem_span(r->ram,ep,16,EXO_GMEM_READ)||
       exo_xr_overlap(ep,16,addr,sizeof ctx)||
       exo_xr_overlap(ep,16,r->commands,r->command_count*16u)||
       exo_xr_overlap(ep,16,r->events,r->event_count*16u))return 17;
    uint32_t link=r->regs->port[port-1];
    if((link&(EXO_XHCI_CCS|EXO_XHCI_PED|EXO_XHCI_PP))!=
       (EXO_XHCI_CCS|EXO_XHCI_PED|EXO_XHCI_PP))return 19; /* Context State Error */
    for(unsigned i=0;i<2;++i)
        if(i+1!=id&&r->slots[i].state==EXO_XR_SLOT_ADDRESSED&&
           r->slots[i].port==port)return 19;
    *candidate=(struct exo_xr_slot){EXO_XR_SLOT_ADDRESSED,port,ep,(unsigned)(dq&1)};
    return 1;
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
    unsigned code=5,slot_id=0,change=0; /* TRB Error */
    struct exo_xr_slot candidate={0};
    uint64_t param=(uint64_t)exo_xr_le32(cmd)|((uint64_t)exo_xr_le32(cmd+4)<<32);
    uint32_t status=exo_xr_le32(cmd+8);
    if(type==23&&!(control&~((63u<<10)|1u))&&!param&&!status)
        code=1; /* Success: No Op */
    else if(r->regs&&type==9&&!param&&!status&&!(control&~((63u<<10)|1u))){
        code=9; /* No Slots Available */
        for(unsigned i=0;i<r->regs->config&&i<2;++i)
            if(r->slots[i].state==EXO_XR_SLOT_FREE){
                slot_id=i+1;candidate.state=EXO_XR_SLOT_ENABLED;
                change=1;code=1;break;
            }
    }else if(r->regs&&(type==10||type==11)&&!status&&
             !(control&~((255u<<24)|(63u<<10)|1u))){
        slot_id=control>>24;
        if(!slot_id||slot_id>2||r->slots[slot_id-1].state==EXO_XR_SLOT_FREE)
            code=11; /* Slot Not Enabled */
        else if(type==10&&!param){code=1;change=1;}
        else if(type==11){
            if(r->slots[slot_id-1].state!=EXO_XR_SLOT_ENABLED)code=19;
            else {code=exo_xr_address(r,&candidate,slot_id,param);change=code==1;}
        }
    }
    exo_xr_put32(ev,(uint32_t)cp);
    exo_xr_put32(ev+4,(uint32_t)(cp>>32));
    exo_xr_put32(ev+8,code<<24);
    exo_xr_put32(ev+12,(slot_id<<24)|(33u<<10)|r->event_cycle);
    if(exo_gmem_write(r->ram,ep,ev,sizeof ev))return EXO_XR_IO;
    /* Commit slot and ring state only after successful event publication. */
    if(change)r->slots[slot_id-1]=candidate;
    ++r->command_index;++r->pending;
    if(++r->event_index==r->event_count){
        r->event_index=0;r->event_cycle^=1u;
    }
    return EXO_XR_OK;
}
#endif
