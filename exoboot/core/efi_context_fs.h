/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_CONTEXT_FS_H
#define EXO_EFI_CONTEXT_FS_H
#include "efi_context.h"
#include "efi_file_ro.h"
/* Bind the immutable boot FAT view before execution. Fixed slots do not
 * overlap R37 media or R38 interactive bindings. Caller owns the FAT
 * view and nonaliasing scratch for the entire execution. */
static inline uint64_t exo_context_volume(void *d,unsigned method,const uint64_t a[5])
{return method?EXO_EFI_UNSUPPORTED:exo_efi_open_volume(d,a);}
static inline uint64_t exo_context_file(void *d,unsigned method,const uint64_t a[5])
{return exo_efi_file_dispatch(d,method,a);}
static inline int exo_context_fs_bind(struct exo_efi_context *c,
    struct exo_efi_file_ro *d,const struct exo_fat *fat,void *scratch,size_t cap)
{
    if(!c||!c->active||c->memory.exited||!d||!fat||!fat->disk||!fat->disk->readonly)return -1;
    uint64_t base=c->region.base,volume=base+0x1b00;
    if(exo_efi_method_find(&c->traps,volume))return -1;
    if(exo_efi_file_init(d,fat,&c->services,base+0xc00,base+0xc20,base+0xc80,scratch,cap))return -1;
    uint64_t methods[10];
    const unsigned arity[10]={5,1,1,3,3,2,2,4,4,1};
    if(exo_efi_method_add(&c->traps,volume,0,2,exo_context_volume,d))return -1;
    for(unsigned i=0;i<10;i++){
        methods[i]=volume+16*(i+1);
        if(exo_efi_method_add(&c->traps,methods[i],i,arity[i],exo_context_file,d))return -1;
    }
    unsigned char a[16],f[88];
    if(exo_efi_file_tables(volume,methods,a,sizeof a,f,sizeof f)||
       exo_gmem_write(&c->guest,d->sfs,a,sizeof a)||
       exo_gmem_write(&c->guest,d->root,f,sizeof f)||
       exo_gmem_write(&c->guest,d->file,f,sizeof f)||
       exo_efi_protocol_add(&c->services,EXO_EFI_CONTEXT_DEVICE_HANDLE,exo_efi_sfs_guid,d->sfs))return -1;
    return 0;
}
#endif
