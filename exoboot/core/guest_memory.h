/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_GUEST_MEMORY_H
#define EXO_GUEST_MEMORY_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define EXO_GMEM_MAX_REGIONS 64u
#define EXO_GMEM_READ 1u
#define EXO_GMEM_WRITE 2u
/* Explicit RAM mappings only; never map MMIO or host-private memory.
 * Caller owns disjoint host buffers, mappings and serialization.
 * No guest virtual translation, pinning, IOMMU or hardware DMA. */
struct exo_gmem_region {
    uint64_t base;
    size_t size;
    unsigned char *ram;
    unsigned permissions;
};
struct exo_gmem { const struct exo_gmem_region *regions; size_t count; };
static inline int exo_gmem_valid(const struct exo_gmem *m)
{
    if(!m||!m->regions||!m->count||m->count>EXO_GMEM_MAX_REGIONS)return 0;
    uint64_t end=0;
    for(size_t i=0;i<m->count;i++){
        const struct exo_gmem_region *r=&m->regions[i];
        if(!r->ram||!r->size||r->size>UINT64_MAX-r->base||
           !r->permissions||(r->permissions&~3u)||(i&&r->base<end))return 0;
        end=r->base+r->size;
    }
    return 1;
}
/* Entire span is preflighted before copying, including holes and permissions. */
static inline int exo_gmem_span(const struct exo_gmem *m,uint64_t addr,size_t n,unsigned perm)
{
    if(!exo_gmem_valid(m)||!n||n>UINT64_MAX-addr||
       (perm!=EXO_GMEM_READ&&perm!=EXO_GMEM_WRITE))return -1;
    size_t left=n;
    for(size_t i=0;i<m->count&&left;i++){
        const struct exo_gmem_region *r=&m->regions[i];
        if(addr>=r->base+r->size)continue;
        if(addr<r->base||!(r->permissions&perm))return -1;
        size_t off=(size_t)(addr-r->base),chunk=r->size-off;
        if(chunk>left)chunk=left;
        left-=chunk;addr+=chunk;
    }
    return left?-1:0;
}
/* Bounce buffer must not alias guest RAM; maps cannot change during copy. */
static inline int exo_gmem_copy(const struct exo_gmem *m,uint64_t addr,
    void *out,const void *in,size_t n)
{
    if(!!out==!!in||exo_gmem_span(m,addr,n,out?EXO_GMEM_READ:EXO_GMEM_WRITE))return -1;
    unsigned char *dst=out;
    const unsigned char *src=in;
    for(size_t i=0;i<m->count&&n;i++){
        const struct exo_gmem_region *r=&m->regions[i];
        if(addr>=r->base+r->size)continue;
        size_t off=(size_t)(addr-r->base),chunk=r->size-off;
        if(chunk>n)chunk=n;
        if(dst){memcpy(dst,r->ram+off,chunk);dst+=chunk;}
        else{memcpy(r->ram+off,src,chunk);src+=chunk;}
        addr+=chunk;n-=chunk;
    }
    return 0;
}
static inline int exo_gmem_read(const struct exo_gmem *m,uint64_t a,void *p,size_t n)
{return exo_gmem_copy(m,a,p,NULL,n);}
static inline int exo_gmem_write(const struct exo_gmem *m,uint64_t a,const void *p,size_t n)
{return exo_gmem_copy(m,a,NULL,p,n);}
#endif
