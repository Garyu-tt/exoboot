/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_keyboard.h"
#include "../exoboot/core/efi_protocol_trap.h"
#define BASE UINT64_C(0x100000)
static unsigned char ram[8*4096];
int main(void)
{
    struct exo_efi_memory m;struct exo_efi_services s;struct exo_efi_keyboard k;
    struct exo_gmem_region region={BASE,sizeof ram,ram,3};struct exo_gmem g={&region,1};
    assert(!exo_efi_memory_init(&m,BASE,8)&&!exo_efi_allocate_at(&m,BASE,2,EXO_EFI_BOOT_DATA));
    assert(!exo_efi_services_init(&s,&m,&g,42));
    assert(!exo_efi_keyboard_init(&k,&s,BASE,0x1234));
    unsigned char table[24];
    assert(!exo_efi_keyboard_table(&k,0x210000,0x210010,table,sizeof table));
    assert(table[16]==0x34&&table[17]==0x12);
    assert(!exo_gmem_write(&g,BASE,table,sizeof table));
    assert(!exo_efi_protocol_add(&s,8,exo_efi_text_in_guid,BASE));
    uint64_t a[5]={BASE,BASE+256,0,0,0};
    ram[256]=0xff;
    assert(!exo_efi_keyboard_ready(&k)&&exo_efi_keyboard_dispatch(&k,1,a)==EXO_EFI_KEY_NOT_READY&&ram[256]==0xff);
    assert(exo_efi_keyboard_push(&k,0,0)==-1);
    assert(exo_efi_keyboard_push(&k,1,'a')==-1);
    assert(exo_efi_keyboard_push(&k,0,0xd800)==-1);
    assert(!exo_efi_keyboard_push(&k,0,'A')&&!exo_efi_keyboard_push(&k,1,0));
    assert(exo_efi_keyboard_ready(&k));
    a[1]=BASE+sizeof ram;
    assert(exo_efi_keyboard_dispatch(&k,1,a)==EXO_EFI_INVALID&&k.count==2);
    a[1]=BASE+256;
    struct exo_efi_protocol_traps t={0};
    assert(!exo_efi_method_add(&t,0x210010,1,2,exo_efi_keyboard_dispatch,&k));
    assert(!exo_efi_call_put(&s.memory,BASE+0x808,BASE+0x1000,8));
    struct exo_efi_amd64_regs cpu={0x210010,BASE+0x808,99,BASE,BASE+256,0,0};
    assert(exo_efi_route_call(&t,0x200000,&g,&cpu,exo_efi_services_dispatch,&s)==1&&!cpu.rax);
    assert(!ram[256]&&ram[258]=='A'&&k.count==1);
    assert(!exo_efi_keyboard_dispatch(&k,1,a)&&ram[256]==1&&!ram[258]&&!k.count);
    for(unsigned i=0;i<EXO_EFI_KEY_QUEUE;i++)assert(!exo_efi_keyboard_push(&k,0,'b'));
    assert(exo_efi_keyboard_push(&k,0,'c')==-1);
    assert(!exo_efi_keyboard_dispatch(&k,1,a)&&!exo_efi_keyboard_push(&k,0,'c'));
    for(unsigned i=0;i<EXO_EFI_KEY_QUEUE-1;i++)
        assert(!exo_efi_keyboard_dispatch(&k,1,a)&&ram[258]=='b');
    assert(!exo_efi_keyboard_dispatch(&k,1,a)&&ram[258]=='c'&&!k.count);
    assert(!exo_efi_keyboard_push(&k,0,13));
    a[1]=0;assert(!exo_efi_keyboard_dispatch(&k,0,a)&&!k.count);
    assert(!exo_efi_exit(&m,m.key)&&exo_efi_keyboard_push(&k,0,'A')==-1);
    assert(exo_efi_keyboard_dispatch(&k,0,a)==EXO_EFI_UNSUPPORTED);
    puts("EFI virtual keyboard queue, reset and AMD64 routing PASS");return 0;
}
