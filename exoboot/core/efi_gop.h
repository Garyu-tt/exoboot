/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_GOP_H
#define EXO_EFI_GOP_H
#include "efi_pool_protocol.h"
#define EXO_GOP_INFO_BYTES 36u
#define EXO_GOP_MODE_BYTES 40u
#define EXO_GOP_INTERFACE_BYTES 32u
#define EXO_GOP_MAX_BYTES (16u*1024u*1024u)
static const unsigned char exo_efi_gop_guid[16]={
    0xde,0xa9,0x42,0x90,0xdc,0x23,0x38,0x4a,0x96,0xfb,0x7a,0xde,0xd0,0x80,0x51,0x6a};
struct exo_gop {
    struct exo_efi_services *services;
    uint64_t interface,frame;
    uint32_t width,height,stride;
    size_t bytes;
};
/* Trusted setup: framebuffer and protocol structures must be disjoint,
 * reserved guest RAM. Fixed BGRX8888 linear framebuffer, no host GPU. */
static inline int exo_gop_init(struct exo_gop *g,struct exo_efi_services *s,
    uint64_t interface,uint64_t frame,unsigned width,unsigned height,unsigned stride)
{
    if(!g||!s||!s->memory.memory||s->memory.memory->exited||
       !width||!height||width>4096||height>4096||stride<width||stride>4096||
       !interface||interface%8||!frame||frame%4096)return -1;
    uint64_t bytes=(uint64_t)stride*height*4;
    if(bytes>EXO_GOP_MAX_BYTES||
       exo_gmem_span(s->memory.ram,interface,32,EXO_GMEM_READ)||
       exo_gmem_span(s->memory.ram,frame,(size_t)bytes,EXO_GMEM_WRITE)||
       exo_efi_call_overlap(interface,32,frame,(size_t)bytes))return -1;
    /* Entire framebuffer must lie in a preallocated descriptor, not
     * conventional RAM that a subsequent pool allocation may reuse. */
    unsigned reserved=0;
    for(size_t i=0;i<s->memory.memory->count;i++){
        const struct exo_efi_range *r=&s->memory.memory->ranges[i];
        uint64_t n=r->pages*EXO_EFI_PAGE;
        if(r->type==EXO_EFI_BOOT_DATA&&frame>=r->base&&frame-r->base<=n&&
           bytes<=n-(frame-r->base))reserved=1;
    }
    if(!reserved)return -1;
    *g=(struct exo_gop){s,interface,frame,width,height,stride,(size_t)bytes};return 0;
}
static inline void exo_gop_info(const struct exo_gop *g,unsigned char p[36])
{
    memset(p,0,36);exo_efi_mem_put(p+4,g->width,4);exo_efi_mem_put(p+8,g->height,4);
    exo_efi_mem_put(p+12,1,4); /* PixelBlueGreenRedReserved8BitPerColor */
    exo_efi_mem_put(p+32,g->stride,4);
}
static inline int exo_gop_tables(const struct exo_gop *g,uint64_t mode,uint64_t info,
    const uint64_t methods[3],void *iface,size_t icap,void *md,size_t mcap,void *in,size_t ncap)
{
    if(!g||!mode||mode%8||!info||info%4||!methods||!methods[0]||!methods[1]||!methods[2]||
       !iface||!md||!in||icap<32||mcap<40||ncap<36)return -1;
    unsigned char a[32]={0},b[40]={0},c[36];
    for(unsigned i=0;i<3;i++)exo_efi_mem_put(a+8*i,methods[i],8);
    exo_efi_mem_put(a+24,mode,8);exo_efi_mem_put(b,1,4);
    exo_efi_mem_put(b+8,info,8);exo_efi_mem_put(b+16,36,8);
    exo_efi_mem_put(b+24,g->frame,8);exo_efi_mem_put(b+32,g->bytes,8);
    exo_gop_info(g,c);
    memcpy(iface,a,32);memcpy(md,b,40);memcpy(in,c,36);return 0;
}
/* Output pointers must be in allocated RAM, not the free arena or FB.
 * QueryMode returns a pool allocation, releasable with FreePool. */
static inline int exo_gop_output(const struct exo_gop *g,uint64_t p)
{
    const struct exo_efi_memory *m=g->services->memory.memory;
    if(exo_efi_call_span(&g->services->memory,p,8,8,EXO_GMEM_WRITE)||
       exo_efi_call_overlap(p,8,g->frame,g->bytes))return -1;
    for(size_t i=0;i<m->count;i++){
        const struct exo_efi_range *r=&m->ranges[i];
        uint64_t n=r->pages*EXO_EFI_PAGE;
        if(exo_efi_alloc_type(r->type)&&p>=r->base&&p-r->base<=n&&8<=n-(p-r->base))return 0;
    }
    return -1;
}
/* Marshaled GOP methods 0 QueryMode, 1 SetMode, 2 Blt (unsupported).
 * Single mode; SetMode(0) clears the complete framebuffer. */
static inline uint64_t exo_gop_dispatch(struct exo_gop *g,unsigned method,const uint64_t a[5])
{
    if(!g||!a||!g->services||g->services->memory.memory->exited)return EXO_EFI_UNSUPPORTED;
    if(a[0]!=g->interface)return EXO_EFI_INVALID;
    if(method>1)return EXO_EFI_UNSUPPORTED;
    if(a[1])return EXO_EFI_UNSUPPORTED;
    if(method==0){
        if(exo_gop_output(g,a[2])||exo_gop_output(g,a[3])||
           exo_efi_call_overlap(a[2],8,a[3],8))return EXO_EFI_INVALID;
        uint64_t pool[5]={EXO_EFI_BOOT_DATA,36,a[3],0,0};
        uint64_t rc=exo_efi_services_dispatch(g->services,5,pool);
        if(rc)return rc;
        uint64_t ptr;unsigned char p[36];exo_gop_info(g,p);
        if(exo_efi_call_read64(&g->services->memory,a[3],&ptr)||
           exo_gmem_write(g->services->memory.ram,ptr,p,sizeof p)||
           exo_efi_call_put(&g->services->memory,a[2],36,8))return EXO_EFI_INVALID;
        return 0;
    }
    if(exo_gmem_span(g->services->memory.ram,g->frame,g->bytes,EXO_GMEM_WRITE))return EXO_EFI_INVALID;
    unsigned char zero[512]={0};
    for(size_t i=0;i<g->bytes;i+=sizeof zero){
        size_t n=g->bytes-i;if(n>sizeof zero)n=sizeof zero;
        if(exo_gmem_write(g->services->memory.ram,g->frame+i,zero,n))return EXO_EFI_INVALID;
    }
    return 0;
}
#endif
