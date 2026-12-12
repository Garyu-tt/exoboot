/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_MMU_VERIFY_H
#define EXOBOOT_P0_MMU_VERIFY_H
#include "p0_mmu_image.h"
/* Independently walk every reachable table entry, not just requested VAs.
 * No dereference of a physical address. Reject shared/cyclic tables,
 * unexpected leaf mappings, malformed flags and unreachable table pages. */
struct p0_pt_audit {
    unsigned visited;
    uint64_t mapped;
};
static inline int p0_pt_audit_walk(const struct p0_image_layout *p,
    const struct p0_pt_image *t,uint64_t base,unsigned final,
    unsigned page,unsigned level,uint64_t prefix,struct p0_pt_audit *a)
{
    if(page>=t->used||(a->visited&(1u<<page)))return 0;
    a->visited|=1u<<page;
    unsigned shift=level==0?30:level==1?21:12;
    unsigned children=0;
    for(unsigned i=0;i<512;i++){
        uint64_t d=t->page[page][i];
        if(!d)continue;
        ++children;
        uint64_t va=prefix|((uint64_t)i<<shift);
        if(level<2){
            uint64_t pa=d&P0_PT_ADDR_MASK;
            if(d!=(pa|3)||pa<base||pa-base>=(uint64_t)t->used*4096||
                !p0_pt_audit_walk(p,t,base,final,(unsigned)((pa-base)/4096),
                    level+1,va,a))return 0;
        }else{
            const struct p0_region_plan *r=0;
            for(unsigned j=0;j<P0_REGION_COUNT;j++){
                const struct p0_region_plan *q=&p->region[j];
                if(q->backing.length&&va>=q->va.base&&va-q->va.base<q->va.length)r=q;
            }
            if(!r)return 0;
            uint64_t pa=r->backing.base+(va-r->va.base);
            unsigned perm=r->final;
            if(final==P0_PT_STAGING||(final==P0_PT_READY&&r==&p->region[P0_GENERATED]))
                perm=r->initial;
            uint64_t flags=UINT64_C(0x0040000000000703);
            if(perm!=P0_RW)flags|=UINT64_C(0x80);
            if(perm!=P0_RX)flags|=UINT64_C(0x0020000000000000);
            if(d!=(pa|flags))return 0;
            ++a->mapped;
        }
    }
    return children!=0;
}
static inline int p0_pt_verify(const struct p0_image_layout *p,
    struct exo_p0_span pool,unsigned final,const struct p0_pt_image *t){
    if(!t||!p0_pt_plan_valid(p,pool,final)||!t->used||
        t->used>P0_PT_PAGES||t->used>pool.length/4096)return 0;
    struct p0_pt_audit a={0};
    return p0_pt_audit_walk(p,t,pool.base,final,0,0,0,&a)&&
        a.visited==((1u<<t->used)-1)&&a.mapped==p->backing_used/4096;
}
#endif
