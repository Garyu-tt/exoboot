/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_MEMORY_CALL_H
#define EXO_EFI_MEMORY_CALL_H
#include "efi_memory.h"
#include "guest_memory.h"
/* Marshaled 64-bit EFI memory service arguments. This is an internal
 * dispatcher, not an x86 call trap. Identity-mapped guest RAM only.
 * Caller freezes execution/mappings and reserves firmware pages before
 * initialization; all state and staging storage are host-owned. */
#define EXO_EFI_ERROR(n) (UINT64_C(0x8000000000000000)|(n))
#define EXO_EFI_INVALID EXO_EFI_ERROR(2)
#define EXO_EFI_UNSUPPORTED EXO_EFI_ERROR(3)
#define EXO_EFI_BUFFER_SMALL EXO_EFI_ERROR(5)
#define EXO_EFI_NO_RESOURCES EXO_EFI_ERROR(9)
#define EXO_EFI_NOT_FOUND EXO_EFI_ERROR(14)
struct exo_efi_owned {uint64_t base,pages;};
struct exo_efi_memory_call {
    struct exo_efi_memory *memory;
    const struct exo_gmem *ram;
    uint64_t image_handle;
    struct exo_efi_owned owned[EXO_EFI_MAP_LIMIT];
};
static inline int exo_efi_call_init(struct exo_efi_memory_call *c,
    struct exo_efi_memory *m,const struct exo_gmem *ram,uint64_t handle)
{
    if(!c||!m||m->exited||!m->key||!m->count||m->count>EXO_EFI_MAP_LIMIT||
       !handle||!exo_gmem_valid(ram))return -1;
    for(size_t i=0;i<m->count;i++){
        const struct exo_efi_range *r=&m->ranges[i];
        if(!r->pages||r->base%EXO_EFI_PAGE||r->pages>SIZE_MAX/EXO_EFI_PAGE||
           r->pages>(UINT64_MAX-r->base)/EXO_EFI_PAGE||
           (r->type!=EXO_EFI_CONVENTIONAL&&!exo_efi_alloc_type(r->type))||
           (i&&r->base<m->ranges[i-1].base+m->ranges[i-1].pages*EXO_EFI_PAGE)||
           exo_gmem_span(ram,r->base,(size_t)r->pages*EXO_EFI_PAGE,EXO_GMEM_WRITE)||
           exo_gmem_span(ram,r->base,(size_t)r->pages*EXO_EFI_PAGE,EXO_GMEM_READ))return -1;
    }
    *c=(struct exo_efi_memory_call){.memory=m,.ram=ram,.image_handle=handle};return 0;
}
static inline int exo_efi_call_span(const struct exo_efi_memory_call *c,
    uint64_t p,size_t n,unsigned align,unsigned perm)
{return !p||p%align||exo_gmem_span(c->ram,p,n,perm);}
static inline int exo_efi_call_read64(const struct exo_efi_memory_call *c,uint64_t p,uint64_t *v)
{
    unsigned char b[8];
    if(exo_efi_call_span(c,p,8,8,EXO_GMEM_READ)||exo_gmem_read(c->ram,p,b,8))return -1;
    *v=0;for(unsigned i=0;i<8;i++)*v|=(uint64_t)b[i]<<(8*i);return 0;
}
static inline int exo_efi_call_put(const struct exo_efi_memory_call *c,uint64_t p,uint64_t v,unsigned n)
{
    unsigned char b[8];exo_efi_mem_put(b,v,n);return exo_gmem_write(c->ram,p,b,n);
}
static inline int exo_efi_call_overlap(uint64_t a,size_t n,uint64_t b,size_t m)
{return a<=b?b-a<n:a-b<m;}
static inline uint64_t exo_efi_call_map(struct exo_efi_memory_call *c,const uint64_t a[5])
{
    uint64_t capacity;
    if(exo_efi_call_read64(c,a[0],&capacity)||
       exo_efi_call_span(c,a[0],8,8,EXO_GMEM_WRITE))return EXO_EFI_INVALID;
    size_t need=c->memory->count*40;
    if(capacity<need){
        /* A size probe must publish descriptor geometry even though no
         * map or valid map key is returned. Linux uses it to reserve slack. */
        const unsigned indices[]={0,2,3,4};
        const size_t sizes[]={8,8,8,4};
        for(unsigned i=0;i<4;i++){
            if(exo_efi_call_span(c,a[indices[i]],sizes[i],i==3?4:8,EXO_GMEM_WRITE))
                return EXO_EFI_INVALID;
            for(unsigned j=0;j<i;j++)
                if(exo_efi_call_overlap(a[indices[i]],sizes[i],a[indices[j]],sizes[j]))
                    return EXO_EFI_INVALID;
        }
        if(exo_efi_call_put(c,a[0],need,8)||exo_efi_call_put(c,a[3],40,8)||
           exo_efi_call_put(c,a[4],1,4))return EXO_EFI_INVALID;
        return EXO_EFI_BUFFER_SMALL;
    }
    const size_t sizes[5]={8,need,8,8,4};
    for(unsigned i=0;i<5;i++){
        if(exo_efi_call_span(c,a[i],sizes[i],i==4?4:8,EXO_GMEM_WRITE))return EXO_EFI_INVALID;
        for(unsigned j=0;j<i;j++)
            if(exo_efi_call_overlap(a[i],sizes[i],a[j],sizes[j]))return EXO_EFI_INVALID;
    }
    unsigned char map[EXO_EFI_MAP_LIMIT*40];uint64_t key;
    if(exo_efi_get_map(c->memory,map,&need,&key))return EXO_EFI_INVALID;
    if(exo_gmem_write(c->ram,a[1],map,need)||exo_efi_call_put(c,a[0],need,8)||
       exo_efi_call_put(c,a[2],key,8)||exo_efi_call_put(c,a[3],40,8)||
       exo_efi_call_put(c,a[4],1,4))return EXO_EFI_INVALID;
    return 0;
}
/* Boot service slot numbers per EFI_BOOT_SERVICES (2,3,4,26).
 * Allocation ownership prevents freeing pages reserved before init.
 * All outputs preflighted before mutation; caller guarantees stable map. */
static inline uint64_t exo_efi_memory_dispatch(struct exo_efi_memory_call *c,
    unsigned slot,const uint64_t a[5])
{
    if(!c||!c->memory||!a||c->memory->exited)return EXO_EFI_UNSUPPORTED;
    if(slot==4)return exo_efi_call_map(c,a);
    if(slot==26)return a[0]!=c->image_handle||exo_efi_exit(c->memory,a[1])?
        EXO_EFI_INVALID:0;
    if(slot==2){
        uint64_t base=0;
        if(a[0]>2||a[1]>UINT32_MAX||!exo_efi_alloc_type((unsigned)a[1])||
           !a[2]||a[2]>SIZE_MAX/EXO_EFI_PAGE||
           exo_efi_call_span(c,a[3],8,8,EXO_GMEM_WRITE))return EXO_EFI_INVALID;
        if(a[0]&&(exo_efi_call_read64(c,a[3],&base)||(a[0]==2&&base%EXO_EFI_PAGE)))
            return EXO_EFI_INVALID;
        size_t i=0;while(i<EXO_EFI_MAP_LIMIT&&c->owned[i].pages)i++;
        if(i==EXO_EFI_MAP_LIMIT)return EXO_EFI_NO_RESOURCES;
        int rc=a[0]==2?exo_efi_allocate_at(c->memory,base,a[2],(unsigned)a[1]):
            a[0]==1?exo_efi_allocate_max(c->memory,a[2],(unsigned)a[1],base,&base):
            exo_efi_allocate_any(c->memory,a[2],(unsigned)a[1],&base);
        if(rc)return a[0]==2?EXO_EFI_NOT_FOUND:EXO_EFI_NO_RESOURCES;
        c->owned[i]=(struct exo_efi_owned){base,a[2]};
        return exo_efi_call_put(c,a[3],base,8)?EXO_EFI_INVALID:0;
    }
    if(slot==3){
        if(!a[1]||a[0]%EXO_EFI_PAGE)return EXO_EFI_INVALID;
        for(size_t i=0;i<EXO_EFI_MAP_LIMIT;i++)
            if(c->owned[i].pages==a[1]&&c->owned[i].base==a[0]){
                if(exo_efi_free(c->memory,a[0],a[1]))return EXO_EFI_INVALID;
                c->owned[i]=(struct exo_efi_owned){0};return 0;
            }
        return EXO_EFI_NOT_FOUND;
    }
    return EXO_EFI_UNSUPPORTED;
}
#endif
