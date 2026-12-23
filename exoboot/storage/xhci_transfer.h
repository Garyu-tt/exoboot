/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_XHCI_TRANSFER_H
#define EXO_XHCI_TRANSFER_H
#include "xhci_rings.h"
#include "virtual_msc_device.h"

/* R09 isolated single-Normal-TRB bulk transfer proof.
 * The provider owns and serializes all objects, supplies nonaliasing bounce
 * memory and immutable guest RAM mappings, and retires bindings on slot or
 * device reset/replacement. No guest-controlled host pointers or real DMA.
 * No Link/chain, EP0 stages, endpoint-context or doorbell integration. */
struct exo_xt {
    struct exo_xr *rings;
    struct exo_msc_device *device;
    const struct exo_rm_manager *media;
    uint64_t base;
    unsigned count,index,cycle,slot,dci,poisoned,stalled;
    void *bounce;
    size_t capacity;
};
static inline int exo_xt_init(struct exo_xt *t,struct exo_xr *r,
    struct exo_msc_device *device,const struct exo_rm_manager *media,
    unsigned slot,unsigned dci,uint64_t base,unsigned count,unsigned cycle,
    void *bounce,size_t capacity)
{
    if(!t||!r||!r->ram||!r->regs||!device||!media||!bounce||!capacity||
       !slot||slot>2||(dci!=2&&dci!=3)||!base||base%64||
       !count||count>EXO_XR_MAX_TRBS||cycle>1||
       r->slots[slot-1].state!=EXO_XR_SLOT_ADDRESSED)
        return EXO_XR_INVALID;
    size_t bytes=(size_t)count*16u;
    if(exo_gmem_span(r->ram,base,bytes,EXO_GMEM_READ)||
       exo_xr_overlap(base,bytes,r->commands,r->command_count*16u)||
       exo_xr_overlap(base,bytes,r->events,r->event_count*16u))
        return EXO_XR_INVALID;
    *t=(struct exo_xt){.rings=r,.device=device,.media=media,.base=base,
        .count=count,.cycle=cycle,.slot=slot,.dci=dci,.bounce=bounce,.capacity=capacity};
    return EXO_XR_OK;
}
/* One complete transfer is one Normal TRB with IOC, no other flags.
 * The provider is responsible for ensuring no alias with other active
 * endpoint rings or contexts. Preflight event and buffer before any device
 * operation; if event publication fails unexpectedly, poison this binding
 * rather than repeat a possibly completed write. */
static inline int exo_xt_step(struct exo_xt *t)
{
    if(!t||!t->rings||t->poisoned||t->stalled)return EXO_XR_INVALID;
    struct exo_xr *r=t->rings;
    const struct exo_xr_slot *s=&r->slots[t->slot-1];
    if(s->state!=EXO_XR_SLOT_ADDRESSED||!s->port||s->port>EXO_XHCI_PORTS||
       !t->device->configuration)return EXO_XR_INVALID;
    uint32_t link=r->regs->port[s->port-1];
    if((link&(EXO_XHCI_CCS|EXO_XHCI_PED|EXO_XHCI_PP))!=
       (EXO_XHCI_CCS|EXO_XHCI_PED|EXO_XHCI_PP))return EXO_XR_INVALID;
    if(t->index>=t->count)return EXO_XR_END;
    if(r->pending>=r->event_count)return EXO_XR_FULL;
    uint64_t tp=t->base+(uint64_t)t->index*16u;
    uint64_t ep=r->events+(uint64_t)r->event_index*16u;
    unsigned char trb[16],event[16]={0};
    if(exo_gmem_read(r->ram,tp,trb,sizeof trb))return EXO_XR_IO;
    uint32_t ctl=exo_xr_le32(trb+12),status=exo_xr_le32(trb+8);
    if((ctl&1u)!=t->cycle)return EXO_XR_EMPTY;
    if(ctl!=((1u<<10)|(1u<<5)|t->cycle)||(status&~0x1ffffu))
        return EXO_XR_INVALID;
    size_t n=status&0x1ffffu;
    uint64_t addr=(uint64_t)exo_xr_le32(trb)|((uint64_t)exo_xr_le32(trb+4)<<32);
    unsigned in=t->dci==3;
    if(!n||n>EXO_BOT_MAX_DATA||n>t->capacity||
       exo_gmem_span(r->ram,addr,n,in?EXO_GMEM_WRITE:EXO_GMEM_READ)||
       exo_xr_overlap(addr,n,t->base,t->count*16u)||
       exo_xr_overlap(addr,n,r->commands,r->command_count*16u)||
       exo_xr_overlap(addr,n,r->events,r->event_count*16u)||
       exo_gmem_span(r->ram,ep,sizeof event,EXO_GMEM_WRITE))
        return EXO_XR_INVALID;
    if(!in&&exo_gmem_read(r->ram,addr,t->bounce,n))return EXO_XR_IO;
    size_t used=0;
    int rc=exo_msc_bulk(t->device,t->media,in?0x81:1,t->bounce,n,&used);
    if(used>n){t->poisoned=1;return EXO_XR_IO;}
    unsigned code=rc?6u:used<n?13u:1u;
    if(rc)used=0;
    if(in&&used&&exo_gmem_write(r->ram,addr,t->bounce,used)){
        t->poisoned=1;return EXO_XR_IO;
    }
    exo_xr_put32(event,(uint32_t)tp);exo_xr_put32(event+4,(uint32_t)(tp>>32));
    exo_xr_put32(event+8,(code<<24)|(uint32_t)(n-used));
    exo_xr_put32(event+12,(t->slot<<24)|(t->dci<<16)|(32u<<10)|r->event_cycle);
    if(exo_gmem_write(r->ram,ep,event,sizeof event)){
        t->poisoned=1;return EXO_XR_IO;
    }
    ++t->index;++r->pending;
    if(rc)t->stalled=1;
    if(++r->event_index==r->event_count){r->event_index=0;r->event_cycle^=1u;}
    return EXO_XR_OK;
}
#endif
