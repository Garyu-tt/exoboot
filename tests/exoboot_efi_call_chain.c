/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_amd64_call.h"
#include "../exoboot/core/efi_memory_call.h"
#define BASE UINT64_C(0x100000)
#define TRAPS UINT64_C(0x200000)
#define RETURN UINT64_C(0x101000)
#define STACK (BASE+0x1808)
#define TABLE (BASE+0x100)
#define SYSTEM (BASE+0x300)
#define ARGS (BASE+0x400)
#define HANDLE UINT64_C(0x1234)
static unsigned char ram[32*4096];
static struct exo_efi_memory memory;
static struct exo_efi_memory_call service;
static struct exo_gmem_region region={BASE,sizeof ram,ram,3};
static struct exo_gmem guest={&region,1};
static unsigned calls;
static uint64_t dispatch(void *ctx,unsigned slot,const uint64_t args[5])
{
    assert(ctx==&service);calls++;
    return exo_efi_memory_dispatch(ctx,slot,args);
}
static uint64_t get(uint64_t p)
{
    uint64_t v;assert(!exo_efi_call_read64(&service,p,&v));return v;
}
static void put(uint64_t p,uint64_t v)
{assert(!exo_efi_call_put(&service,p,v,8));}
static uint64_t invoke(unsigned slot,uint64_t a,uint64_t b,uint64_t c,uint64_t d,uint64_t e)
{
    uint64_t table=get(SYSTEM+96);
    assert(table==TABLE);
    uint64_t target=get(table+24+slot*8);
    struct exo_efi_amd64_regs cpu={target,STACK,UINT64_MAX,a,b,c,d};
    put(STACK,RETURN);put(STACK+40,e);
    assert(exo_efi_amd64_call(TRAPS,&guest,&cpu,dispatch,&service)==1);
    assert(cpu.rip==RETURN&&cpu.rsp==STACK+8);
    return cpu.rax;
}
int main(void)
{
    assert(!exo_efi_memory_init(&memory,BASE,32));
    assert(!exo_efi_allocate_at(&memory,BASE,4,EXO_EFI_BOOT_DATA));
    assert(!exo_efi_call_init(&service,&memory,&guest,HANDLE));
    uint64_t slots[EXO_EFI_BS_SLOTS];unsigned char bs[EXO_EFI_BS_BYTES],st[EXO_EFI_ST_BYTES];
    assert(!exo_efi_trap_slots(TRAPS,slots)&&!exo_efi_boot_table(bs,sizeof bs,slots));
    struct exo_efi_st_config cfg={.vendor=BASE+0x20,.runtime=BASE+0x800,.boot=TABLE};
    assert(!exo_efi_system_table(st,sizeof st,&cfg));
    assert(!exo_gmem_write(&guest,TABLE,bs,sizeof bs)&&!exo_gmem_write(&guest,SYSTEM,st,sizeof st));
    assert(!invoke(EXO_EFI_BS_ALLOCATE_PAGES,0,EXO_EFI_LOADER_DATA,2,ARGS+64,0));
    uint64_t ptr=get(ARGS+64);
    assert(ptr==BASE+4*4096&&memory.key==3);
    assert(invoke(EXO_EFI_BS_GET_MEMORY_MAP,ARGS,0,ARGS+8,ARGS+16,ARGS+24)==EXO_EFI_BUFFER_SMALL);
    assert(get(ARGS)==120);
    assert(!invoke(EXO_EFI_BS_GET_MEMORY_MAP,ARGS,BASE+0x1000,ARGS+8,ARGS+16,ARGS+24));
    uint64_t key=get(ARGS+8);
    assert(key==3&&get(ARGS+16)==40&&ram[0x418]==1);
    assert(!invoke(EXO_EFI_BS_FREE_PAGES,ptr,2,0,0,0));
    assert(invoke(EXO_EFI_BS_EXIT_BOOT_SERVICES,HANDLE,key,0,0,0)==EXO_EFI_INVALID);
    assert(!invoke(EXO_EFI_BS_GET_MEMORY_MAP,ARGS,BASE+0x1000,ARGS+8,ARGS+16,ARGS+24));
    assert(!invoke(EXO_EFI_BS_EXIT_BOOT_SERVICES,HANDLE,get(ARGS+8),0,0,0));
    assert(memory.exited);
    assert(invoke(EXO_EFI_BS_ALLOCATE_PAGES,0,EXO_EFI_LOADER_DATA,1,ARGS+64,0)==EXO_EFI_UNSUPPORTED);
    assert(calls==8+1);
    puts("EFI binary tables -> AMD64 marshalling -> memory services PASS");return 0;
}
