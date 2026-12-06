/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_CONTEXT_INTERACTIVE_H
#define EXO_EFI_CONTEXT_INTERACTIVE_H
#include "efi_context.h"
#include "efi_keyboard.h"
#include "efi_gop_blt.h"
/* Fixed nonoverlapping metadata slots, compatible with media binding.
 * Bind once before execution. On failure discard the context. */
struct exo_context_interactive {
    struct exo_efi_keyboard keyboard;
    struct exo_gop gop;
    void *row;
    size_t capacity;
};
static inline uint64_t exo_context_gop_method(void *ctx,unsigned m,const uint64_t a[5])
{return exo_gop_dispatch(&((struct exo_context_interactive *)ctx)->gop,m,a);}
static inline uint64_t exo_context_gop_wide(void *ctx,unsigned m,const uint64_t a[10])
{
    struct exo_context_interactive *d=ctx;
    return m==2?exo_gop_blt(&d->gop,a,d->row,d->capacity):EXO_EFI_UNSUPPORTED;
}
static inline int exo_context_interactive_bind(struct exo_efi_context *c,
    struct exo_context_interactive *d,unsigned width,unsigned height,unsigned stride,
    void *row,size_t capacity)
{
    if(!c||!d||!c->active||c->memory.exited||!row||
       !width||!height||width>4096||height>4096||stride<width||stride>4096||
       capacity<(size_t)width*4)return -1;
    uint64_t base=c->region.base,frame,bytes=(uint64_t)stride*height*4;
    if(bytes>EXO_GOP_MAX_BYTES||exo_efi_method_find(&c->traps,base+0x1a00))return -1;
    memset(d,0,sizeof *d);d->row=row;d->capacity=capacity;
    if(exo_efi_allocate_any(&c->memory,(bytes+4095)/4096,EXO_EFI_BOOT_DATA,&frame)||
       exo_gop_init(&d->gop,&c->services,base+0xb00,frame,width,height,stride)||
       exo_efi_keyboard_init(&d->keyboard,&c->services,base+0xba0,base+0xbc0))return -1;
    uint64_t methods[3]={base+0x1a00,base+0x1a10,base+0x1a20};
    uint64_t reset=base+0x1a30,read=base+0x1a40;
    if(exo_efi_method_add(&c->traps,methods[0],0,4,exo_context_gop_method,d)||
       exo_efi_method_add(&c->traps,methods[1],1,2,exo_context_gop_method,d)||
       exo_efi_method_add_wide(&c->traps,methods[2],2,10,exo_context_gop_wide,d)||
       exo_efi_method_add(&c->traps,reset,0,2,exo_efi_keyboard_dispatch,&d->keyboard)||
       exo_efi_method_add(&c->traps,read,1,2,exo_efi_keyboard_dispatch,&d->keyboard))return -1;
    unsigned char a[32],m[40],i[36],k[24],st[120];
    if(exo_gop_tables(&d->gop,base+0xb20,base+0xb50,methods,a,sizeof a,m,sizeof m,i,sizeof i)||
       exo_efi_keyboard_table(&d->keyboard,reset,read,k,sizeof k)||
       exo_gmem_write(&c->guest,base+0xb00,a,sizeof a)||
       exo_gmem_write(&c->guest,base+0xb20,m,sizeof m)||
       exo_gmem_write(&c->guest,base+0xb50,i,sizeof i)||
       exo_gmem_write(&c->guest,base+0xba0,k,sizeof k)||
       exo_efi_protocol_add(&c->services,3,exo_efi_gop_guid,base+0xb00)||
       exo_efi_protocol_add(&c->services,3,exo_efi_text_in_guid,base+0xba0)||
       exo_gmem_read(&c->guest,c->system,st,sizeof st))return -1;
    exo_efi_mem_put(st+40,3,8);exo_efi_mem_put(st+48,base+0xba0,8);
    exo_efi_table_header(st,sizeof st,EXO_EFI_SYSTEM_SIGNATURE);
    if(exo_gmem_write(&c->guest,c->system,st,sizeof st))return -1;
    uint64_t args[5]={d->gop.interface,0,0,0,0};
    return exo_gop_dispatch(&d->gop,1,args)?-1:0;
}
#endif
