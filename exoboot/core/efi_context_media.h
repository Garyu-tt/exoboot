/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_CONTEXT_MEDIA_H
#define EXO_EFI_CONTEXT_MEDIA_H
#include "efi_context.h"
#include "efi_block_io.h"
/* Fixed slots in the bootstrap's reserved metadata and trap pages.
 * Bind before first instruction; caller owns media and separate scratch.
 * On setup failure discard context. No hotplug. Read-only by default. */
struct exo_context_media {
    struct exo_media_bus bus;
    struct exo_efi_block_io block[2];
};
static inline uint64_t exo_context_block_method(void *d,unsigned m,const uint64_t a[5])
{return exo_efi_block_dispatch(d,m,a);}
static inline int exo_context_media_bind(struct exo_efi_context *c,
    struct exo_context_media *d,const struct exo_block *disk,const struct exo_block *iso,
    void *scratch,size_t cap)
{
    if(!c||!c->active||c->memory.exited||!d||(!disk&&!iso)||!scratch)return -1;
    /* Only one binding per context, before guest execution. */
    if(c->services.protocol_count!=3||
       exo_efi_method_find(&c->traps,c->region.base+0x1900)||
       exo_efi_method_find(&c->traps,c->region.base+0x1940))return -1;
    memset(d,0,sizeof *d);
    if((disk&&exo_media_attach(&d->bus,0,disk))||
       (iso&&exo_media_attach(&d->bus,1,iso)))return -1;
    uint64_t base=c->region.base;
    const unsigned arity[4]={2,5,5,1};
    for(unsigned i=0;i<2;i++){
        if(!d->bus.slots[i])continue;
        uint64_t iface=base+0x700+i*0x80,media=iface+48;
        uint64_t handle=i?EXO_EFI_CONTEXT_DEVICE_HANDLE:4;
        uint64_t methods[4];
        if(exo_efi_block_init(&d->block[i],&d->bus,i,&c->guest,&c->memory,
            iface,i+1,scratch,cap,0))return -1;
        for(unsigned j=0;j<4;j++){
            methods[j]=base+0x1900+i*0x40+j*16;
            if(exo_efi_method_add(&c->traps,methods[j],j,arity[j],
                exo_context_block_method,&d->block[i]))return -1;
        }
        unsigned char a[48],m[32];
        if(exo_efi_block_tables(&d->block[i],media,methods,a,sizeof a,m,sizeof m)||
           exo_gmem_write(&c->guest,iface,a,sizeof a)||
           exo_gmem_write(&c->guest,media,m,sizeof m)||
           exo_efi_protocol_add(&c->services,handle,exo_efi_block_guid,iface))return -1;
    }
    return 0;
}
#endif
