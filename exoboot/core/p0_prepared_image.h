/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_PREPARED_IMAGE_H
#define EXOBOOT_P0_PREPARED_IMAGE_H
#include "p0_mmu_verify.h"
/* Offline preparation for one diagnostic image. All addresses are model
 * inputs; the buffers are ordinary host memory, not physical mappings.
 * No executable permission, launch, or hardware ownership is granted. */
struct p0_prepared_image {
    struct p0_image_layout layout;
    struct p0_pt_image tables;
    unsigned ready;
};
static inline int p0_disjoint_buffers(const void *a,size_t an,const void *b,size_t bn){
    uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;
    return an<=UINTPTR_MAX-x&&bn<=UINTPTR_MAX-y&&
        (x+an<=y||y+bn<=x);
}
static inline int p0_prepare_image(const uint8_t *elf,size_t n,
    struct exo_p0_span va,struct exo_p0_span backing,struct exo_p0_span pool,
    struct exo_p0_rw_request ctx,uint64_t stack_bytes,
    uint8_t *bytes,size_t capacity,struct p0_prepared_image *out)
{
    if(!elf||!bytes||!out||
       !p0_disjoint_buffers(elf,n,bytes,capacity)||
       !p0_disjoint_buffers(out,sizeof *out,bytes,capacity)||
       !p0_disjoint_buffers(out,sizeof *out,elf,n))return 0;
    out->ready=0;
    struct exo_p0_elf_plan e;
    if(!p0_plan_image(elf,n,va,backing,4096,ctx,stack_bytes,&out->layout)||
       !exo_p0_elf_plan(elf,n,va,4096,&e)||out->layout.backing_used>capacity||
       !p0_pt_build(&out->layout,pool,0,&out->tables)||
       !p0_pt_verify(&out->layout,pool,0,&out->tables))return 0;
    /* Every byte is initialized; ELF gaps and the guard have no backing.
     * Copy only the two file-backed segments into the compact buffer. */
    for(size_t i=0;i<(size_t)out->layout.backing_used;i++)bytes[i]=0;
    for(unsigned j=0;j<2;j++){
        size_t at=(size_t)(out->layout.region[j].backing.base-backing.base);
        for(size_t i=0;i<(size_t)e.segment[j].bytes;i++)
            bytes[at+i]=elf[(size_t)e.segment[j].offset+i];
    }
    out->ready=1;return 1;
}
#endif
