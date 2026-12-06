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
/* Signature matches the AMD64 trap dispatcher without depending on it. */
static inline uint64_t exo_efi_services_dispatch(void *ctx,unsigned slot,const uint64_t a[5])
{
    struct exo_efi_services *s=ctx;
    if(!s||!s->memory.memory||!a||s->memory.memory->exited)return EXO_EFI_UNSUPPORTED;
    switch(slot){
    case 5:return exo_efi_pool_allocate(s,a);
    case 6:return exo_efi_pool_free(s,a[0]);
    case 16:return exo_efi_protocol_lookup(s,0,a);
    case 37:return exo_efi_protocol_lookup(s,1,a);
    case 40:case 41:case 42:return exo_efi_util_dispatch(&s->memory,slot,a);
    default:return exo_efi_memory_dispatch(&s->memory,slot,a);
    }
}
#endif
