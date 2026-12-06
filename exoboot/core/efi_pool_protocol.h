/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_POOL_PROTOCOL_H
#define EXO_EFI_POOL_PROTOCOL_H
#include "efi_memory_call.h"
#include "efi_util.h"
#define EXO_EFI_PROTOCOL_LIMIT 64u
struct exo_efi_protocol_entry {
    uint64_t handle,interface;
    unsigned char guid[16];
};
struct exo_efi_services {
    struct exo_efi_memory_call memory;
    struct exo_efi_owned pool[EXO_EFI_MAP_LIMIT];
    struct exo_efi_protocol_entry protocols[EXO_EFI_PROTOCOL_LIMIT];
    unsigned protocol_count;
};
/* Trusted caller initializes once and registers static protocols before
 * exposing boot services. No concurrent mutation or reentrant calls. */
static inline int exo_efi_services_init(struct exo_efi_services *s,
    struct exo_efi_memory *m,const struct exo_gmem *ram,uint64_t handle)
{
    if(!s)return -1;
    struct exo_efi_memory_call c;
    if(exo_efi_call_init(&c,m,ram,handle))return -1;
    memset(s,0,sizeof *s);s->memory=c;return 0;
}
static inline int exo_efi_protocol_add(struct exo_efi_services *s,
    uint64_t handle,const unsigned char guid[16],uint64_t interface)
{
    if(!s||!s->memory.memory||s->memory.memory->exited||!handle||!guid||
       s->protocol_count>=EXO_EFI_PROTOCOL_LIMIT||
       exo_efi_call_span(&s->memory,interface,1,1,EXO_GMEM_READ))return -1;
    for(unsigned i=0;i<s->protocol_count;i++)
        if(s->protocols[i].handle==handle&&!memcmp(s->protocols[i].guid,guid,16))return -1;
    struct exo_efi_protocol_entry *e=&s->protocols[s->protocol_count++];
    e->handle=handle;e->interface=interface;memcpy(e->guid,guid,16);
    return 0;
}
/* One or more whole pages per pool allocation; metadata remains outside
 * guest RAM. No sub-page packing or zeroing contract. Exact free only.
 * Separate ownership records prohibit FreePages on a pool allocation. */
static inline uint64_t exo_efi_pool_allocate(struct exo_efi_services *s,const uint64_t a[5])
{
    if(a[0]>UINT32_MAX||!exo_efi_alloc_type((unsigned)a[0])||
       a[1]>SIZE_MAX-(EXO_EFI_PAGE-1)||
       exo_efi_call_span(&s->memory,a[2],8,8,EXO_GMEM_WRITE))return EXO_EFI_INVALID;
    uint64_t pages=a[1]?(a[1]+EXO_EFI_PAGE-1)/EXO_EFI_PAGE:1;
    size_t i=0;while(i<EXO_EFI_MAP_LIMIT&&s->pool[i].pages)i++;
    if(i==EXO_EFI_MAP_LIMIT)return EXO_EFI_NO_RESOURCES;
    struct exo_efi_memory *m=s->memory.memory;
    for(size_t j=0;j<m->count;j++){
        struct exo_efi_range r=m->ranges[j];
        if(r.type!=EXO_EFI_CONVENTIONAL)continue;
        /* A successful pool pointer may not be NULL. */
        uint64_t skip=!r.base;
        if(r.pages<=skip||pages>r.pages-skip)continue;
        uint64_t base=r.base+skip*EXO_EFI_PAGE;
        if(exo_efi_allocate_at(m,base,pages,(unsigned)a[0]))continue;
        s->pool[i]=(struct exo_efi_owned){base,pages};
        return exo_efi_call_put(&s->memory,a[2],base,8)?EXO_EFI_INVALID:0;
    }
    return EXO_EFI_NO_RESOURCES;
}
static inline uint64_t exo_efi_pool_free(struct exo_efi_services *s,uint64_t ptr)
{
    if(!ptr)return EXO_EFI_INVALID;
    for(size_t i=0;i<EXO_EFI_MAP_LIMIT;i++)
        if(s->pool[i].pages&&s->pool[i].base==ptr){
            if(exo_efi_free(s->memory.memory,ptr,s->pool[i].pages))return EXO_EFI_INVALID;
            s->pool[i]=(struct exo_efi_owned){0};return 0;
        }
    return EXO_EFI_INVALID;
}
/* Static HandleProtocol and LocateProtocol (Registration must be NULL).
 * GUID stored in EFI memory byte order. Return first registered match
 * for LocateProtocol; no protocol notifications or open tracking. */
static inline uint64_t exo_efi_protocol_lookup(struct exo_efi_services *s,
    unsigned locate,const uint64_t a[5])
{
    uint64_t handle=locate?0:a[0],guid=locate?a[0]:a[1],out=a[2];
    if(locate&&a[1])return EXO_EFI_UNSUPPORTED;
    if((!locate&&!handle)||exo_efi_call_span(&s->memory,guid,16,1,EXO_GMEM_READ)||
       exo_efi_call_span(&s->memory,out,8,8,EXO_GMEM_WRITE))return EXO_EFI_INVALID;
    unsigned char bytes[16];
    if(exo_gmem_read(s->memory.ram,guid,bytes,16))return EXO_EFI_INVALID;
    unsigned known=0;
    for(unsigned i=0;i<s->protocol_count;i++){
        const struct exo_efi_protocol_entry *e=&s->protocols[i];
        if(!locate&&e->handle!=handle)continue;
        known=1;
        if(!memcmp(e->guid,bytes,16))
            return exo_efi_call_put(&s->memory,out,e->interface,8)?EXO_EFI_INVALID:0;
    }
    return locate?EXO_EFI_NOT_FOUND:known?EXO_EFI_UNSUPPORTED:EXO_EFI_INVALID;
}
/* Static registry enumeration. ByRegisterNotify is unsupported.
 * Deduplicate handles, preserve deterministic registration order. */
static inline uint64_t exo_efi_handles(struct exo_efi_services *s,unsigned pool,const uint64_t a[5])
{
    struct exo_efi_memory_call *c=&s->memory;
    unsigned char guid[16],wire[EXO_EFI_PROTOCOL_LIMIT*8];
    uint64_t handles[EXO_EFI_PROTOCOL_LIMIT];
    unsigned count=0;
    if(a[0]>2)return EXO_EFI_INVALID;
    if(a[0]==1)return EXO_EFI_UNSUPPORTED;
    if(a[0]==2&&(exo_efi_call_span(c,a[1],16,1,EXO_GMEM_READ)||
       exo_gmem_read(c->ram,a[1],guid,16)))return EXO_EFI_INVALID;
    if(a[2]||exo_efi_call_span(c,a[3],8,8,EXO_GMEM_WRITE))return EXO_EFI_INVALID;
    for(unsigned i=0;i<s->protocol_count;i++){
        const struct exo_efi_protocol_entry *e=&s->protocols[i];
        if(a[0]==2&&memcmp(e->guid,guid,16))continue;
        unsigned j=0;while(j<count&&handles[j]!=e->handle)j++;
        if(j==count){handles[count]=e->handle;exo_efi_mem_put(wire+8*count,e->handle,8);count++;}
    }
    if(!count)return EXO_EFI_NOT_FOUND;
    size_t bytes=8u*count;
    if(pool){
        if(exo_efi_call_span(c,a[4],8,8,EXO_GMEM_WRITE)||
           exo_efi_call_overlap(a[3],8,a[4],8))return EXO_EFI_INVALID;
        /* Reserve the allocation before publishing either output.
         * Outputs must not reside in the newly allocated free range. */
        for(size_t i=0;i<c->memory->count;i++){
            struct exo_efi_range q=c->memory->ranges[i];
            if(q.type==EXO_EFI_CONVENTIONAL&&
               (exo_efi_call_overlap(q.base,(size_t)q.pages*EXO_EFI_PAGE,a[3],8)||
                exo_efi_call_overlap(q.base,(size_t)q.pages*EXO_EFI_PAGE,a[4],8)))return EXO_EFI_INVALID;
        }
        uint64_t alloc[5]={EXO_EFI_BOOT_DATA,bytes,a[4],0,0},ptr;
        uint64_t rc=exo_efi_pool_allocate(s,alloc);if(rc)return rc;
        if(exo_efi_call_read64(c,a[4],&ptr)||exo_gmem_write(c->ram,ptr,wire,bytes)||
           exo_efi_call_put(c,a[3],count,8))return EXO_EFI_INVALID;
        return 0;
    }
    uint64_t cap;
    if(exo_efi_call_read64(c,a[3],&cap))return EXO_EFI_INVALID;
    if(cap<bytes)return exo_efi_call_put(c,a[3],bytes,8)?EXO_EFI_INVALID:EXO_EFI_BUFFER_SMALL;
    if(exo_efi_call_span(c,a[4],bytes,8,EXO_GMEM_WRITE)||
       exo_efi_call_overlap(a[3],8,a[4],bytes))return EXO_EFI_INVALID;
    return exo_gmem_write(c->ram,a[4],wire,bytes)||
        exo_efi_call_put(c,a[3],bytes,8)?EXO_EFI_INVALID:0;
}
/* Static OpenProtocol GET_PROTOCOL only. No driver ownership or
 * open-count tracking. Agent must be a known handle; optional controller
 * must be known if supplied. Six arguments are marshaled by wide trap. */
static inline uint64_t exo_efi_open_get(void *ctx,unsigned method,const uint64_t a[10])
{
    struct exo_efi_services *s=ctx;
    if(!s||!a||!s->memory.memory||s->memory.memory->exited||method!=0)return EXO_EFI_UNSUPPORTED;
    if(a[5]!=2)return EXO_EFI_UNSUPPORTED;
    unsigned agent=0,controller=!a[4];
    for(unsigned i=0;i<s->protocol_count;i++){
        agent|=s->protocols[i].handle==a[3];
        controller|=s->protocols[i].handle==a[4];
    }
    if(!agent||!controller)return EXO_EFI_INVALID;
    return exo_efi_protocol_lookup(s,0,a);
}
/* Signature matches the AMD64 trap dispatcher without depending on it. */
static inline uint64_t exo_efi_services_dispatch(void *ctx,unsigned slot,const uint64_t a[5])
{
    struct exo_efi_services *s=ctx;
    if(!s||!s->memory.memory||!a||s->memory.memory->exited)return EXO_EFI_UNSUPPORTED;
    switch(slot){
    case 5:return exo_efi_pool_allocate(s,a);
    case 6:return exo_efi_pool_free(s,a[0]);
    case 16:return exo_efi_protocol_lookup(s,0,a);
    case 19:return exo_efi_handles(s,0,a);
    case 36:return exo_efi_handles(s,1,a);
    case 37:return exo_efi_protocol_lookup(s,1,a);
    case 40:case 41:case 42:return exo_efi_util_dispatch(&s->memory,slot,a);
    default:return exo_efi_memory_dispatch(&s->memory,slot,a);
    }
}
#endif
