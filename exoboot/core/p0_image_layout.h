/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_IMAGE_LAYOUT_H
#define EXOBOOT_P0_IMAGE_LAYOUT_H
#include "p0_elf_plan.h"
#include "p0_witness_layout.h"
enum p0_region { P0_CODE,P0_RODATA,P0_GENERATED,P0_WRITABLE,P0_GUARD,P0_STACK,P0_REGION_COUNT };
enum p0_permission { P0_UNMAPPED=0,P0_R=1,P0_RW=3,P0_RX=5 };
struct p0_region_plan {
    struct exo_p0_span va, backing;
    enum p0_permission initial, final;
};
struct p0_image_layout {
    struct p0_region_plan region[P0_REGION_COUNT];
    struct exo_p0_call_storage call;
    uint64_t entry,backing_used;
};
/* Address geometry only. The caller supplies independently owned virtual
 * and backing windows. No mapping, relocation, physical allocation or
 * permission change. Preserve ELF linked VAs; pack backing separately.
 * Guard and gaps consume virtual space but no backing pages. */
static inline int p0_plan_image(const uint8_t *elf,size_t len,
    struct exo_p0_span va,struct exo_p0_span backing,uint64_t g,
    struct exo_p0_rw_request ctx,uint64_t stack_bytes,struct p0_image_layout *out)
{
    struct exo_p0_elf_plan e;
    if(!out||!exo_p0_elf_plan(elf,len,va,g,&e)||!backing.length||
       backing.length>UINT64_MAX-backing.base||
       (backing.base&(g-1))||(backing.length&(g-1))||
       !ctx.alignment||(ctx.alignment&(ctx.alignment-1))||ctx.alignment>g)
        return 0;
    struct p0_image_layout p={0};
    p.entry=e.entry;
    p.region[P0_CODE].va=e.segment[0].mapped;
    p.region[P0_RODATA].va=e.segment[1].mapped;
    uint64_t cur=e.segment[1].mapped.base+e.segment[1].mapped.length;
    uint64_t end=va.base+va.length,mask=g-1;
    if(!exo_p0_layout_take(&p.region[P0_GENERATED].va,&cur,end,P0_V2_STAGING_BYTES,mask))
        return 0;
    uint64_t rw=cur;
    if(!exo_p0_plan_call_storage((struct exo_p0_span){rw,end-rw},
        (struct exo_p0_rw_request){P0_V2_WORKSPACE_BYTES,P0_V2_WORKSPACE_ALIGN},
        (struct exo_p0_rw_request){P0_V2_RECEIPT_BYTES,P0_V2_RECEIPT_ALIGN},ctx,&p.call))
        return 0;
    if(!exo_p0_layout_take(&p.region[P0_WRITABLE].va,&cur,end,
        p.call.context.base+p.call.context.length-rw,mask)||
       !exo_p0_layout_take(&p.region[P0_GUARD].va,&cur,end,g,mask)||
       !exo_p0_layout_take(&p.region[P0_STACK].va,&cur,end,stack_bytes,mask))return 0;
    const enum p0_permission final[]={P0_RX,P0_R,P0_RX,P0_RW,P0_UNMAPPED,P0_RW};
    cur=backing.base;end=backing.base+backing.length;
    for(unsigned i=0;i<P0_REGION_COUNT;i++){
        if(i==P0_GUARD)continue;
        if(!exo_p0_layout_take(&p.region[i].backing,&cur,end,p.region[i].va.length,mask))return 0;
        p.region[i].initial=P0_RW;p.region[i].final=final[i];
    }
    p.backing_used=cur-backing.base;
    *out=p;return 1;
}
#endif
