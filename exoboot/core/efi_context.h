/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_CONTEXT_H
#define EXO_EFI_CONTEXT_H
#include "efi_map.h"
#include "efi_loaded_image.h"
#include "efi_console.h"
#include "efi_protocol_trap.h"
/* Single-instance, identity-mapped AMD64 bootstrap. All state is owned
 * by caller; do not move the initialized context or its RAM. No CPU
 * execution. The runtime must implement instruction fetch and trap hooks.
 * No real runtime services; a zeroed guest placeholder is published. */
#define EXO_EFI_CONTEXT_META_PAGES 4u
#define EXO_EFI_CONTEXT_STACK_PAGES 16u
#define EXO_EFI_CONTEXT_MIN_RAM (2u*1024u*1024u)
#define EXO_EFI_CONTEXT_IMAGE_HANDLE UINT64_C(1)
#define EXO_EFI_CONTEXT_DEVICE_HANDLE UINT64_C(2)
#define EXO_EFI_CONTEXT_CONSOLE_HANDLE UINT64_C(3)
struct exo_efi_context {
    struct exo_gmem_region region;
    struct exo_gmem guest;
    struct exo_efi_memory memory;
    struct exo_efi_services services;
    struct exo_efi_protocol_traps traps;
    struct exo_efi_text text;
    struct exo_efi_amd64_regs initial;
    uint64_t system,boot,trap_base,image_base,image_bytes,stack_base,return_trap;
    unsigned active;
};
static inline int exo_efi_context_init_policy(struct exo_efi_context *c,void *ram,size_t bytes,
    uint64_t base,const void *file,size_t file_bytes,void *staging,size_t staging_bytes,
    const unsigned char device_guid[16],unsigned trusted_pic)
{
    if(!c||!ram||!file||!staging||!device_guid||!base||base%4096||
       bytes<EXO_EFI_CONTEXT_MIN_RAM||bytes%4096||bytes>UINT64_MAX-base||
       base+bytes>UINT64_C(0x800000000000))return -1;
    struct exo_efi_pe_info q;
    if(exo_efi_pe_inspect(file,file_bytes,EXO_PE_X64,&q)||q.image_size>staging_bytes)return -1;
    /* Guest RAM, source, staging and context must be nonaliasing. */
    memset(c,0,sizeof *c);
    c->region=(struct exo_gmem_region){base,bytes,ram,3};
    c->guest=(struct exo_gmem){&c->region,1};
    c->system=base+0x100;c->boot=base+0x200;c->trap_base=base+0x1000;
    c->return_trap=base+0x1f00;
    c->stack_base=base+EXO_EFI_CONTEXT_META_PAGES*4096;
    if(exo_efi_memory_init(&c->memory,base,bytes/4096)||
       exo_efi_allocate_at(&c->memory,base,EXO_EFI_CONTEXT_META_PAGES,EXO_EFI_BOOT_DATA)||
       exo_efi_allocate_at(&c->memory,c->stack_base,EXO_EFI_CONTEXT_STACK_PAGES,EXO_EFI_LOADER_DATA))return -1;
    c->image_base=q.preferred_base;c->image_bytes=q.image_size;
    if(!c->image_base||exo_efi_allocate_at(&c->memory,c->image_base,q.image_size/4096,EXO_EFI_LOADER_CODE)){
        if(exo_efi_allocate_any(&c->memory,q.image_size/4096,EXO_EFI_LOADER_CODE,&c->image_base))return -1;
    }
    uint64_t entry;
    if(exo_efi_map_policy(file,file_bytes,EXO_PE_X64,c->image_base,staging,staging_bytes,&entry,trusted_pic)||
       exo_efi_services_init(&c->services,&c->memory,&c->guest,EXO_EFI_CONTEXT_IMAGE_HANDLE))return -1;
    /* Prepare all metadata before writing. Fixed offsets within the
     * four reserved pages; trap cells have no executable backing. */
    unsigned char meta[4096]={0},path[256],dev[24],image[96],text[80];
    size_t path_size;
    uint64_t slots[EXO_EFI_BS_SLOTS],methods[9];
    const unsigned arity[9]={2,2,2,4,2,2,1,3,2};
    if(exo_efi_trap_slots(c->trap_base,slots))return -1;
    /* The wide trap is disjoint from boot, console, media, GOP, SFS. */
    slots[EXO_EFI_BS_OPEN_PROTOCOL]=base+0x1c00;
    if(exo_efi_method_add_wide(&c->traps,slots[EXO_EFI_BS_OPEN_PROTOCOL],0,6,
        exo_efi_open_get,&c->services)||
       exo_efi_boot_table(meta+0x200,sizeof meta-0x200,slots))return -1;
    struct exo_efi_st_config st={.vendor=base+0x80,.vendor_revision=1,
        .con_out_handle=EXO_EFI_CONTEXT_CONSOLE_HANDLE,.con_out=base+0x600,
        .stderr_handle=EXO_EFI_CONTEXT_CONSOLE_HANDLE,.stderr_interface=base+0x600,
        .runtime=base+0x900,.boot=c->boot};
    if(exo_efi_system_table(meta+0x100,sizeof meta-0x100,&st)||
       exo_efi_boot_path(EXO_PE_X64,path,sizeof path,&path_size)||
       exo_efi_vendor_path(device_guid,dev,sizeof dev))return -1;
    struct exo_efi_loaded_image li={.system=c->system,.device=EXO_EFI_CONTEXT_DEVICE_HANDLE,
        .path=base+0x400,.base=c->image_base,.size=c->image_bytes};
    if(exo_efi_loaded_image_table(&li,image,sizeof image))return -1;
    const char *vendor="Exoboot experimental";
    for(size_t i=0;i<strlen(vendor);i++)meta[0x80+2*i]=(unsigned char)vendor[i];
    memcpy(meta+0x400,path,path_size);memcpy(meta+0x500,dev,sizeof dev);memcpy(meta+0x540,image,sizeof image);
    /* Reserved, caller-owned RAM; the environment starts with clean
     * metadata and stack. On setup failure discard the entire context. */
    if(exo_gmem_write(&c->guest,base,meta,sizeof meta)||
       exo_gmem_write(&c->guest,c->image_base,staging,q.image_size)||
       exo_text_init(&c->text,&c->services,base+0x600,base+0x680))return -1;
    for(unsigned i=0;i<9;i++){
        methods[i]=base+0x1800+i*16;
        if(exo_efi_method_add(&c->traps,methods[i],i,arity[i],exo_text_dispatch,&c->text))return -1;
    }
    if(exo_text_table(&c->text,methods,text,sizeof text)||
       exo_gmem_write(&c->guest,base+0x600,text,sizeof text)||
       exo_efi_protocol_add(&c->services,EXO_EFI_CONTEXT_IMAGE_HANDLE,exo_efi_loaded_image_guid,base+0x540)||
       exo_efi_protocol_add(&c->services,EXO_EFI_CONTEXT_DEVICE_HANDLE,exo_efi_device_path_guid,base+0x500)||
       exo_efi_protocol_add(&c->services,EXO_EFI_CONTEXT_CONSOLE_HANDLE,exo_efi_text_out_guid,base+0x600))return -1;
    unsigned char zero[4096]={0};
    for(unsigned i=0;i<EXO_EFI_CONTEXT_STACK_PAGES;i++)
        if(exo_gmem_write(&c->guest,c->stack_base+i*4096,zero,sizeof zero))return -1;
    /* Microsoft x64 entry: 32-byte shadow space and return cell. */
    uint64_t rsp=c->stack_base+EXO_EFI_CONTEXT_STACK_PAGES*4096-40;
    if(exo_efi_call_put(&c->services.memory,rsp,c->return_trap,8))return -1;
    c->initial=(struct exo_efi_amd64_regs){entry,rsp,0,EXO_EFI_CONTEXT_IMAGE_HANDLE,c->system,0,0};
    c->active=1;return 0;
}
static inline int exo_efi_context_init(struct exo_efi_context *c,void *ram,size_t bytes,
    uint64_t base,const void *file,size_t file_bytes,void *staging,size_t staging_bytes,
    const unsigned char device_guid[16])
{return exo_efi_context_init_policy(c,ram,bytes,base,file,file_bytes,staging,staging_bytes,device_guid,0);}
/* Single-image Exit: valid calls terminate the image, never resume
 * the instruction after Exit. Nonempty ExitData is not supported.
 * Keep the original EFI_STATUS for the diagnostic host. */
static inline uint64_t exo_efi_context_dispatch(void *ctx,unsigned slot,const uint64_t a[5])
{
    struct exo_efi_context *c=ctx;
    if(slot!=EXO_EFI_BS_EXIT)return exo_efi_services_dispatch(&c->services,slot,a);
    if(c->memory.exited)return EXO_EFI_UNSUPPORTED;
    if(a[0]!=EXO_EFI_CONTEXT_IMAGE_HANDLE)return EXO_EFI_INVALID;
    if(a[2])return EXO_EFI_UNSUPPORTED;
    c->active=0;
    return a[1];
}
/* 2 = image returned or called Exit; 1 = service handled; 0 = normal CPU
 * instruction; -1 = invalid trap. Runtime must own actual CPU state.
 * The return sentinel terminates this single-image experiment. */
static inline int exo_efi_context_step(struct exo_efi_context *c,struct exo_efi_amd64_regs *regs)
{
    if(!c||!c->active||!regs)return -1;
    if(regs->rip==c->return_trap){c->active=0;return 2;}
    if(regs->rip>c->return_trap&&regs->rip-c->return_trap<16)return -1;
    int rc=exo_efi_route_call(&c->traps,c->trap_base,&c->guest,regs,
        exo_efi_context_dispatch,c);
    if(rc==1&&!c->active){regs->rip=c->return_trap;return 2;}
    return rc;
}
#endif
