/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_MMU_IMAGE_H
#define EXOBOOT_P0_MMU_IMAGE_H
#include "p0_image_layout.h"
/* Offline AArch64 stage-1 EL1 descriptor image, 4 KiB granule, 39-bit
 * lower VA, <=40-bit PA, AttrIndx 0 (normal memory, externally defined).
 * No system-register writes, cache maintenance or live table changes. */
#define P0_PT_PAGES 16u
#define P0_PT_ENTRIES 512u
#define P0_PT_PAGE UINT64_C(4096)
#define P0_PT_PA_LIMIT (UINT64_C(1)<<40)
#define P0_PT_VA_LIMIT (UINT64_C(1)<<39)
#define P0_PT_ADDR_MASK UINT64_C(0x000000fffffff000)
/* Preserve numeric values 0/1 for existing offline callers. */
enum p0_pt_phase { P0_PT_STAGING=0, P0_PT_EXECUTING=1, P0_PT_READY=2 };
static inline enum p0_permission p0_pt_perm(const struct p0_region_plan *r,
    unsigned region,unsigned phase){
    if(phase==P0_PT_STAGING)return r->initial;
    if(phase==P0_PT_READY&&region==P0_GENERATED)return P0_RW;
    return r->final;
}
struct p0_pt_image {
    uint64_t page[P0_PT_PAGES][P0_PT_ENTRIES];
    unsigned used;
};
static inline int p0_pt_span(struct exo_p0_span s,uint64_t limit){
    return s.length&&!(s.base&4095)&&!(s.length&4095)&&
        s.base<limit&&s.length<=limit-s.base;
}
static inline int p0_pt_overlap(struct exo_p0_span a,struct exo_p0_span b){
    return a.length&&b.length&&a.base<b.base+b.length&&b.base<a.base+a.length;
}
static inline uint64_t p0_pt_leaf(uint64_t pa,enum p0_permission perm){
    /* Valid page, inner shareable, AF, UXN, EL1-only access.
     * AP[2] read-only for R/RX; PXN for non-executable mappings. */
    return pa|UINT64_C(0x703)|(UINT64_C(1)<<54)|
        (perm==P0_RW?0:UINT64_C(1)<<7)|
        (perm==P0_RX?0:UINT64_C(1)<<53);
}
static inline int p0_pt_add(struct p0_pt_image *t,uint64_t base,
    uint64_t va,uint64_t pa,enum p0_permission perm,unsigned capacity){
    unsigned at=0;
    for(unsigned level=0;level<2;level++){
        unsigned slot=(unsigned)(va>>(level?21:30))&511;
        uint64_t *d=&t->page[at][slot];
        if(!*d){
            if(t->used>=capacity)return 0;
            *d=(base+(uint64_t)t->used++*P0_PT_PAGE)|3;
        }
        at=(unsigned)(((*d&P0_PT_ADDR_MASK)-base)/P0_PT_PAGE);
    }
    unsigned slot=(unsigned)(va>>12)&511;
    if(t->page[at][slot])return 0;
    t->page[at][slot]=p0_pt_leaf(pa,perm);return 1;
}
static inline int p0_pt_plan_valid(const struct p0_image_layout *p,
    struct exo_p0_span tables,unsigned final){
    if(!p||final>P0_PT_READY||!p0_pt_span(tables,P0_PT_PA_LIMIT)||
        tables.length>P0_PT_PAGES*P0_PT_PAGE)return 0;
    const enum p0_permission expected[]={P0_RX,P0_R,P0_RX,P0_RW,P0_UNMAPPED,P0_RW};
    uint64_t total=0;
    for(unsigned i=0;i<P0_REGION_COUNT;i++){
        const struct p0_region_plan *r=&p->region[i];
        if(!p0_pt_span(r->va,P0_PT_VA_LIMIT)||r->final!=expected[i])return 0;
        if(i==P0_GUARD){
            if(r->va.length!=4096||r->backing.base||r->backing.length||r->initial)return 0;
        }else{
            if(!p0_pt_span(r->backing,P0_PT_PA_LIMIT)||r->va.length!=r->backing.length||
                r->initial!=P0_RW||p0_pt_overlap(r->backing,tables))return 0;
            total+=r->backing.length;
        }
        for(unsigned j=0;j<i;j++){
            if(p0_pt_overlap(r->va,p->region[j].va)||
                p0_pt_overlap(r->backing,p->region[j].backing))return 0;
        }
    }
    if(total!=p->backing_used||p->entry!=p->region[P0_CODE].va.base||
        p->region[P0_GUARD].va.base+4096!=p->region[P0_STACK].va.base)return 0;
    return 1;
}
/* Independent offline snapshots: staging RW/NX, ready static RX/R with
 * generated RW/NX, executing generated RX. No live transition implied.
 * On refusal used=0; discard all table bytes. */
static inline int p0_pt_build(const struct p0_image_layout *p,
    struct exo_p0_span tables,unsigned final,struct p0_pt_image *t){
    if(!t)return 0;
    t->used=0;
    if(!p0_pt_plan_valid(p,tables,final))return 0;
    for(unsigned i=0;i<P0_PT_PAGES;i++)
        for(unsigned j=0;j<P0_PT_ENTRIES;j++)t->page[i][j]=0;
    t->used=1;
    unsigned capacity=(unsigned)(tables.length/P0_PT_PAGE);
    for(unsigned i=0;i<P0_REGION_COUNT;i++){
        const struct p0_region_plan *r=&p->region[i];
        if(i==P0_GUARD)continue;
        for(uint64_t off=0;off<r->va.length;off+=P0_PT_PAGE){
            if(!p0_pt_add(t,tables.base,r->va.base+off,r->backing.base+off,
                p0_pt_perm(r,i,final),capacity)){t->used=0;return 0;}
        }
    }
    return 1;
}
#endif
