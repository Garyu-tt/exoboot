/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_memory_call.h"
static unsigned char ram[16*4096];
#define BASE UINT64_C(0x100000)
static uint64_t get(struct exo_efi_memory_call *c,uint64_t a)
{uint64_t v;assert(!exo_efi_call_read64(c,a,&v));return v;}
int main(void)
{
    struct exo_efi_memory m;struct exo_efi_memory_call c;
    struct exo_gmem_region region={BASE,sizeof ram,ram,3};struct exo_gmem g={&region,1};
    assert(!exo_efi_memory_init(&m,BASE,16));
    assert(!exo_efi_allocate_at(&m,BASE,2,EXO_EFI_BOOT_DATA));
    m.ranges[1].base=BASE+4096;
    assert(exo_efi_call_init(&c,&m,&g,0x123)==-1);
    m.ranges[1].base=BASE+8192;
    assert(!exo_efi_call_init(&c,&m,&g,0x123));
    uint64_t a[5]={BASE,0,BASE+8,BASE+16,BASE+24};
    assert(!exo_efi_call_put(&c,BASE+8,UINT64_C(0x123456789abcdef0),8));
    assert(!exo_efi_call_put(&c,BASE+24,UINT64_C(0x1122334400000000),8));
    memset(ram+256,0xa5,80);
    assert(exo_efi_memory_dispatch(&c,4,a)==EXO_EFI_BUFFER_SMALL&&get(&c,BASE)==80);
    assert(get(&c,BASE+16)==40&&get(&c,BASE+24)==UINT64_C(0x1122334400000001));
    assert(get(&c,BASE+8)==UINT64_C(0x123456789abcdef0)&&m.key==2);
    for(unsigned i=0;i<80;i++)assert(ram[256+i]==0xa5);
    assert(!exo_efi_call_put(&c,BASE,79,8));
    a[1]=BASE+256;
    a[3]=BASE+8; /* Overlapping output: reject before mutating any scalar. */
    assert(exo_efi_memory_dispatch(&c,4,a)==EXO_EFI_INVALID&&get(&c,BASE)==79);
    a[3]=BASE+16;
    a[4]=BASE+sizeof ram;
    assert(exo_efi_memory_dispatch(&c,4,a)==EXO_EFI_INVALID&&get(&c,BASE)==79);
    a[4]=BASE+24;
    assert(exo_efi_memory_dispatch(&c,4,a)==EXO_EFI_BUFFER_SMALL&&get(&c,BASE)==80);
    for(unsigned i=0;i<80;i++)assert(ram[256+i]==0xa5);
    assert(get(&c,BASE+8)==UINT64_C(0x123456789abcdef0)&&m.key==2);
    a[1]=BASE+256;
    assert(!exo_efi_memory_dispatch(&c,4,a)&&get(&c,BASE+8)==2&&get(&c,BASE+16)==40);
    assert(ram[24]==1&&ram[256]==EXO_EFI_BOOT_DATA);
    uint64_t stale=get(&c,BASE+8);
    a[2]=BASE;assert(exo_efi_memory_dispatch(&c,4,a)==EXO_EFI_INVALID);
    uint64_t alloc[5]={0,EXO_EFI_LOADER_DATA,2,BASE+64,0};
    assert(!exo_efi_memory_dispatch(&c,2,alloc)&&get(&c,BASE+64)==BASE+8192);
    alloc[3]=BASE+sizeof ram;assert(exo_efi_memory_dispatch(&c,2,alloc)==EXO_EFI_INVALID&&m.key==3);
    uint64_t freea[5]={BASE,2,0,0,0};
    assert(exo_efi_memory_dispatch(&c,3,freea)==EXO_EFI_NOT_FOUND);
    freea[0]=BASE+8192;assert(!exo_efi_memory_dispatch(&c,3,freea)&&m.key==4);
    alloc[0]=1;alloc[3]=BASE+64;
    assert(!exo_efi_call_put(&c,alloc[3],BASE+0xafff,8));
    assert(!exo_efi_memory_dispatch(&c,2,alloc)&&get(&c,alloc[3])==BASE+0x9000);
    uint64_t before=m.key;
    assert(!exo_efi_call_put(&c,alloc[3],BASE+0x2ffe,8));
    assert(exo_efi_memory_dispatch(&c,2,alloc)==EXO_EFI_NO_RESOURCES&&m.key==before);
    assert(get(&c,alloc[3])==BASE+0x2ffe);
    freea[0]=BASE+0x9000;assert(!exo_efi_memory_dispatch(&c,3,freea));
    assert(!exo_efi_call_put(&c,alloc[3],UINT64_MAX,8));
    assert(!exo_efi_memory_dispatch(&c,2,alloc)&&get(&c,alloc[3])==BASE+0xe000);
    freea[0]=BASE+0xe000;assert(!exo_efi_memory_dispatch(&c,3,freea));
    uint64_t exit[5]={0x123,stale,0,0,0};
    assert(exo_efi_memory_dispatch(&c,26,exit)==EXO_EFI_INVALID&&!m.exited);
    a[2]=BASE+8;assert(!exo_efi_memory_dispatch(&c,4,a));
    exit[1]=get(&c,BASE+8);exit[0]=0x124;
    assert(exo_efi_memory_dispatch(&c,26,exit)==EXO_EFI_INVALID);
    exit[0]=0x123;assert(!exo_efi_memory_dispatch(&c,26,exit)&&m.exited);
    assert(exo_efi_memory_dispatch(&c,4,a)==EXO_EFI_UNSUPPORTED);
    puts("EFI memory calls through checked guest RAM PASS");return 0;
}
