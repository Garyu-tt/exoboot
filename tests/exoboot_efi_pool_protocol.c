/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_pool_protocol.h"
#define BASE UINT64_C(0x100000)
static unsigned char ram[16*4096];
static uint64_t get(struct exo_efi_services *s,uint64_t p)
{uint64_t v;assert(!exo_efi_call_read64(&s->memory,p,&v));return v;}
int main(void)
{
    struct exo_efi_memory m;struct exo_efi_services s;
    struct exo_gmem_region r={BASE,sizeof ram,ram,3};struct exo_gmem g={&r,1};
    assert(!exo_efi_memory_init(&m,BASE,16));
    assert(!exo_efi_allocate_at(&m,BASE,2,EXO_EFI_BOOT_DATA));
    assert(!exo_efi_services_init(&s,&m,&g,42));
    uint64_t alloc[5]={EXO_EFI_LOADER_DATA,4097,BASE+64,0,0};
    assert(!exo_efi_services_dispatch(&s,5,alloc)&&m.key==3);
    uint64_t ptr=get(&s,BASE+64);assert(ptr==BASE+8192&&s.pool[0].pages==2);
    uint64_t freep[5]={ptr,2,0,0,0};
    assert(exo_efi_services_dispatch(&s,3,freep)==EXO_EFI_NOT_FOUND);
    freep[0]++;assert(exo_efi_services_dispatch(&s,6,freep)==EXO_EFI_INVALID&&m.key==3);
    freep[0]=ptr;assert(!exo_efi_services_dispatch(&s,6,freep)&&m.key==4);
    assert(exo_efi_services_dispatch(&s,6,freep)==EXO_EFI_INVALID&&m.key==4);
    alloc[2]=BASE+sizeof ram;assert(exo_efi_services_dispatch(&s,5,alloc)==EXO_EFI_INVALID);
    alloc[2]=BASE+64;alloc[1]=UINT64_MAX;assert(exo_efi_services_dispatch(&s,5,alloc)==EXO_EFI_INVALID);
    alloc[1]=0;assert(!exo_efi_services_dispatch(&s,5,alloc)&&s.pool[0].pages==1);
    unsigned char guid[16]={1,2,3,4,5,6};
    memcpy(ram+128,guid,16);
    assert(!exo_efi_protocol_add(&s,10,guid,BASE+512));
    assert(exo_efi_protocol_add(&s,10,guid,BASE+520)==-1);
    assert(!exo_efi_protocol_add(&s,11,guid,BASE+520));
    uint64_t a[5]={11,BASE+128,BASE+80,0,0};
    assert(!exo_efi_services_dispatch(&s,16,a)&&get(&s,BASE+80)==BASE+520);
    a[0]=12;assert(exo_efi_services_dispatch(&s,16,a)==EXO_EFI_INVALID);
    a[0]=BASE+128;a[1]=0;
    assert(!exo_efi_services_dispatch(&s,37,a)&&get(&s,BASE+80)==BASE+512);
    ram[128]=0;assert(exo_efi_services_dispatch(&s,37,a)==EXO_EFI_NOT_FOUND);
    a[2]=BASE+sizeof ram;assert(exo_efi_services_dispatch(&s,37,a)==EXO_EFI_INVALID);
    unsigned char other[16]={9};
    assert(!exo_efi_protocol_add(&s,10,other,BASE+528));
    assert(!exo_efi_protocol_add(&s,12,other,BASE+536));
    memcpy(ram+128,guid,16);
    uint64_t h[5]={0,0,0,BASE+256,0};
    assert(exo_efi_services_dispatch(&s,19,h)==EXO_EFI_BUFFER_SMALL&&get(&s,BASE+256)==24);
    h[4]=BASE+264;
    assert(!exo_efi_services_dispatch(&s,19,h)&&get(&s,BASE+264)==10&&
        get(&s,BASE+272)==11&&get(&s,BASE+280)==12);
    h[0]=2;h[1]=BASE+128;
    assert(!exo_efi_services_dispatch(&s,19,h)&&get(&s,BASE+256)==16);
    h[4]=BASE+256;assert(exo_efi_services_dispatch(&s,19,h)==EXO_EFI_INVALID);
    h[4]=BASE+288;h[2]=1;assert(exo_efi_services_dispatch(&s,36,h)==EXO_EFI_INVALID);
    h[2]=0;
    assert(!exo_efi_services_dispatch(&s,36,h)&&get(&s,BASE+256)==2);
    uint64_t list=get(&s,BASE+288);
    assert(get(&s,list)==10&&get(&s,list+8)==11);
    uint64_t release[5]={list,0,0,0,0};assert(!exo_efi_services_dispatch(&s,6,release));
    h[0]=1;assert(exo_efi_services_dispatch(&s,36,h)==EXO_EFI_UNSUPPORTED);
    h[0]=2;ram[128]=0;assert(exo_efi_services_dispatch(&s,36,h)==EXO_EFI_NOT_FOUND);
    uint64_t exit[5]={42,m.key,0,0,0};assert(!exo_efi_services_dispatch(&s,26,exit));
    assert(exo_efi_services_dispatch(&s,5,alloc)==EXO_EFI_UNSUPPORTED);
    assert(exo_efi_protocol_add(&s,12,guid,BASE+512)==-1);
    assert(exo_efi_services_dispatch(&s,36,h)==EXO_EFI_UNSUPPORTED);
    puts("EFI pool, protocol lookup and handle enumeration PASS");return 0;
}
