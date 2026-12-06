/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_MEMORY_H
#define EXO_EFI_MEMORY_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
/* Internal memory map model, not the firmware-call ABI. No host pointers.
 * Caller serializes use and owns the actual guest RAM mappings. */
#define EXO_EFI_PAGE 4096u
#define EXO_EFI_MAP_LIMIT 128u
enum exo_efi_memtype { EXO_EFI_RESERVED=0, EXO_EFI_LOADER_CODE=1,
    EXO_EFI_LOADER_DATA=2, EXO_EFI_BOOT_CODE=3, EXO_EFI_BOOT_DATA=4,
    EXO_EFI_CONVENTIONAL=7 };
struct exo_efi_range {uint64_t base,pages;uint32_t type;};
struct exo_efi_memory {
    struct exo_efi_range ranges[EXO_EFI_MAP_LIMIT];
    size_t count;
    uint64_t key;
    unsigned exited;
};
static inline int exo_efi_memory_init(struct exo_efi_memory *m,uint64_t base,uint64_t pages)
{
    if(!m||base%EXO_EFI_PAGE||!pages||pages>(UINT64_MAX-base)/EXO_EFI_PAGE)return -1;
    memset(m,0,sizeof *m);m->ranges[0]=(struct exo_efi_range){base,pages,EXO_EFI_CONVENTIONAL};
    m->count=1;m->key=1;return 0;
}
static inline int exo_efi_alloc_type(unsigned type)
{return type>=EXO_EFI_LOADER_CODE&&type<=EXO_EFI_BOOT_DATA;}
/* Allocate an exact physical range from one conventional descriptor.
 * Preserve state on failure; no change to underlying RAM contents. */
static inline int exo_efi_allocate_at(struct exo_efi_memory *m,uint64_t base,
    uint64_t pages,unsigned type)
{
    if(!m||m->exited||m->key==UINT64_MAX||!exo_efi_alloc_type(type)||
       !pages||base%EXO_EFI_PAGE||pages>(UINT64_MAX-base)/EXO_EFI_PAGE)return -1;
    for(size_t i=0;i<m->count;i++){
        struct exo_efi_range a=m->ranges[i];
        if(a.type!=EXO_EFI_CONVENTIONAL||base<a.base)continue;
        uint64_t before=(base-a.base)/EXO_EFI_PAGE;
        if(before>=a.pages||pages>a.pages-before)continue;
        uint64_t after=a.pages-before-pages;
        size_t extra=!!before+!!after;
        if(extra>EXO_EFI_MAP_LIMIT-m->count)return -1;
        memmove(m->ranges+i+1+extra,m->ranges+i+1,(m->count-i-1)*sizeof a);
        size_t j=i;
        if(before)m->ranges[j++]=(struct exo_efi_range){a.base,before,a.type};
        m->ranges[j++]=(struct exo_efi_range){base,pages,type};
        if(after)m->ranges[j]=(struct exo_efi_range){base+pages*EXO_EFI_PAGE,after,a.type};
        m->count+=extra;m->key++;return 0;
    }
    return -1;
}
static inline int exo_efi_allocate_any(struct exo_efi_memory *m,uint64_t pages,
    unsigned type,uint64_t *base)
{
    if(!m||!base||!pages)return -1;
    for(size_t i=0;i<m->count;i++)
        if(m->ranges[i].type==EXO_EFI_CONVENTIONAL&&m->ranges[i].pages>=pages){
            uint64_t a=m->ranges[i].base;
            if(exo_efi_allocate_at(m,a,pages,type))return -1;
            *base=a;return 0;
        }
    return -1;
}
/* Allocate at the highest available page-aligned address whose entire
 * range is at or below the inclusive maximum physical address. */
static inline int exo_efi_allocate_max(struct exo_efi_memory *m,uint64_t pages,
    unsigned type,uint64_t max,uint64_t *base)
{
    if(!m||!base||m->exited||!exo_efi_alloc_type(type)||!pages||
       pages>UINT64_MAX/EXO_EFI_PAGE)return -1;
    for(size_t i=m->count;i>0;i--){
        struct exo_efi_range r=m->ranges[i-1];
        if(r.type!=EXO_EFI_CONVENTIONAL||r.base>max||r.pages<pages)continue;
        uint64_t avail=(max-r.base)/EXO_EFI_PAGE;
        if((max-r.base)%EXO_EFI_PAGE==EXO_EFI_PAGE-1)avail++;
        if(avail>r.pages)avail=r.pages;
        if(avail<pages)continue;
        uint64_t a=r.base+(avail-pages)*EXO_EFI_PAGE;
        if(exo_efi_allocate_at(m,a,pages,type))continue;
        *base=a;return 0;
    }
    return -1;
}
/* R21 supports freeing entire original allocated descriptors only.
 * Merge adjacent conventional ranges, retaining sorted nonoverlap. */
static inline int exo_efi_free(struct exo_efi_memory *m,uint64_t base,uint64_t pages)
{
    if(!m||m->exited||m->key==UINT64_MAX||!pages)return -1;
    for(size_t i=0;i<m->count;i++){
        struct exo_efi_range *a=&m->ranges[i];
        if(a->base!=base||a->pages!=pages||!exo_efi_alloc_type(a->type))continue;
        a->type=EXO_EFI_CONVENTIONAL;
        if(i&&m->ranges[i-1].type==EXO_EFI_CONVENTIONAL&&
           m->ranges[i-1].base+m->ranges[i-1].pages*EXO_EFI_PAGE==a->base){
            m->ranges[i-1].pages+=a->pages;
            memmove(a,a+1,(m->count-i-1)*sizeof *a);m->count--;i--;a=&m->ranges[i];
        }
        if(i+1<m->count&&m->ranges[i+1].type==EXO_EFI_CONVENTIONAL&&
           a->base+a->pages*EXO_EFI_PAGE==m->ranges[i+1].base){
            a->pages+=m->ranges[i+1].pages;
            memmove(a+1,a+2,(m->count-i-2)*sizeof *a);m->count--;
        }
        m->key++;return 0;
    }
    return -1;
}
/* EFI_MEMORY_DESCRIPTOR v1, fixed 40-byte little-endian wire records.
 * A size query returns -2 and required bytes; key only on success.
 * No runtime attributes or virtual-address translation in R21. */
static inline void exo_efi_mem_put(unsigned char *p,uint64_t v,unsigned n)
{for(unsigned i=0;i<n;i++)p[i]=(unsigned char)(v>>(8*i));}
static inline int exo_efi_get_map(const struct exo_efi_memory *m,void *out,
    size_t *bytes,uint64_t *key)
{
    if(!m||!bytes||!key||m->exited)return -1;
    size_t need=m->count*40;
    if(!out||*bytes<need){*bytes=need;return -2;}
    unsigned char *p=out;
    for(size_t i=0;i<m->count;i++,p+=40){
        memset(p,0,40);exo_efi_mem_put(p,m->ranges[i].type,4);
        exo_efi_mem_put(p+8,m->ranges[i].base,8);
        exo_efi_mem_put(p+24,m->ranges[i].pages,8);
        exo_efi_mem_put(p+32,8,8); /* EFI_MEMORY_WB */
    }
    *bytes=need;*key=m->key;return 0;
}
static inline int exo_efi_exit(struct exo_efi_memory *m,uint64_t key)
{
    if(!m||m->exited||key!=m->key)return -1;
    m->exited=1;return 0;
}
#endif
