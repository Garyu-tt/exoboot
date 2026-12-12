/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_MMU_DELTA_H
#define EXOBOOT_P0_MMU_DELTA_H
#include "p0_mmu_verify.h"
struct p0_pt_delta {
    uint64_t va, descriptor_pa, before, after;
    unsigned page, slot;
};
/* Offline delta for one generated page. Both snapshots must pass the
 * independent auditor, with identical table topology and all unrelated
 * entries unchanged. No live page table access or TLB operations. */
static inline int p0_pt_plan_delta(const struct p0_image_layout *p,
    struct exo_p0_span pool,unsigned from,unsigned to,
    const struct p0_pt_image *old,const struct p0_pt_image *next,
    struct p0_pt_delta *out){
    if(!out||!p||!old||!next||
       !((from==P0_PT_READY&&to==P0_PT_EXECUTING)||
         (from==P0_PT_EXECUTING&&to==P0_PT_READY))||
       p->region[P0_GENERATED].va.length!=4096||
       !p0_pt_verify(p,pool,from,old)||!p0_pt_verify(p,pool,to,next)||
       old->used!=next->used)return 0;
    struct p0_pt_delta d={0};
    unsigned count=0;
    for(unsigned i=0;i<old->used;i++)for(unsigned j=0;j<512;j++){
        uint64_t a=old->page[i][j],b=next->page[i][j];
        if(a==b)continue;
        if(++count!=1||(a^b)!=((UINT64_C(1)<<53)|UINT64_C(0x80))||
           (a&P0_PT_ADDR_MASK)!=p->region[P0_GENERATED].backing.base)return 0;
        d=(struct p0_pt_delta){p->region[P0_GENERATED].va.base,
            pool.base+(uint64_t)i*4096+(uint64_t)j*8,a,b,i,j};
    }
    if(count!=1)return 0;
    /* Verify the changed entry is the leaf reached by the target VA. */
    unsigned at=0;
    for(unsigned level=0;level<2;level++){
        unsigned slot=(unsigned)(d.va>>(level?21:30))&511;
        uint64_t a=old->page[at][slot]&P0_PT_ADDR_MASK;
        at=(unsigned)((a-pool.base)/4096);
    }
    if(at!=d.page||((d.va>>12)&511)!=d.slot)return 0;
    *out=d;return 1;
}
#endif
