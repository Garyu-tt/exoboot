/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_WITNESS_LAYOUT_H
#define EXOBOOT_P0_WITNESS_LAYOUT_H
#include "p0_reservation_layout.h"
/* AArch64 V2 ABI, qualified against the pinned receiver header by CI.
 * These are sizes, not shared C structs or physical addresses. */
enum { P0_V2_WORKSPACE_BYTES=4656, P0_V2_WORKSPACE_ALIGN=16,
       P0_V2_RECEIPT_BYTES=24, P0_V2_RECEIPT_ALIGN=8,
       P0_V2_STAGING_BYTES=1024 };
struct exo_p0_witness_layout {
    struct exo_p0_span code, rodata, generated, writable, guard, stack;
    struct exo_p0_call_storage call;
};
/* Offline geometry for the fixed diagnostic witness. The supplied span
 * must already belong to the platform. No mapping, relocation, copying,
 * cache maintenance or execution occurs. Code and rodata describe size
 * requirements only; this does NOT rebase a linked ET_EXEC image.
 * Context and stack capacity must be justified separately by the caller. */
static inline int exo_p0_plan_witness(struct exo_p0_span owned,uint64_t granule,
    uint64_t code_bytes,uint64_t ro_bytes,struct exo_p0_rw_request context,
    uint64_t stack_bytes,struct exo_p0_witness_layout *out)
{
    if(!out||granule<16||(granule&(granule-1))||!owned.length||
       owned.length>UINT64_MAX-owned.base||!context.alignment||
       (context.alignment&(context.alignment-1))||context.alignment>granule)
        return 0;
    uint64_t mask=granule-1;
    if((owned.base&mask)||(owned.length&mask))return 0;
    uint64_t cur=owned.base,end=owned.base+owned.length;
    struct exo_p0_witness_layout v;
    if(!exo_p0_layout_take(&v.code,&cur,end,code_bytes,mask)||
       !exo_p0_layout_take(&v.rodata,&cur,end,ro_bytes,mask)||
       !exo_p0_layout_take(&v.generated,&cur,end,P0_V2_STAGING_BYTES,mask))
        return 0;
    uint64_t rw=cur;
    if(!exo_p0_plan_call_storage((struct exo_p0_span){rw,end-rw},
        (struct exo_p0_rw_request){P0_V2_WORKSPACE_BYTES,P0_V2_WORKSPACE_ALIGN},
        (struct exo_p0_rw_request){P0_V2_RECEIPT_BYTES,P0_V2_RECEIPT_ALIGN},
        context,&v.call))return 0;
    uint64_t bytes=v.call.context.base+v.call.context.length-rw;
    if(!exo_p0_layout_take(&v.writable,&cur,end,bytes,mask)||
       !exo_p0_layout_take(&v.guard,&cur,end,granule,mask)||
       !exo_p0_layout_take(&v.stack,&cur,end,stack_bytes,mask))return 0;
    *out=v;return 1;
}
#endif
