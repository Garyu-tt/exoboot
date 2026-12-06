/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_console.h"
#include "../exoboot/core/efi_protocol_trap.h"
#define BASE UINT64_C(0x100000)
static unsigned char ram[16*4096];
static void str(unsigned off,const char *s)
{for(size_t i=0;i<=strlen(s);i++){ram[off+2*i]=(unsigned char)s[i];ram[off+2*i+1]=0;}}
int main(void)
{
    struct exo_efi_memory m;struct exo_efi_services s;struct exo_efi_text t;
    struct exo_gmem_region r={BASE,sizeof ram,ram,3};struct exo_gmem g={&r,1};
    assert(!exo_efi_memory_init(&m,BASE,16)&&!exo_efi_allocate_at(&m,BASE,4,EXO_EFI_BOOT_DATA));
    assert(!exo_efi_services_init(&s,&m,&g,42));
    assert(!exo_text_init(&t,&s,BASE,BASE+128)&&ram[128]==1&&ram[136]==7&&ram[148]==1);
    uint64_t methods[9];const unsigned arity[9]={2,2,2,4,2,2,1,3,2};
    struct exo_efi_protocol_traps traps={0};
    for(unsigned i=0;i<9;i++){
        methods[i]=0x210000+i*16;
        assert(!exo_efi_method_add(&traps,methods[i],i,arity[i],exo_text_dispatch,&t));
    }
    unsigned char table[80];assert(!exo_text_table(&t,methods,table,sizeof table));
    assert(!exo_gmem_write(&g,BASE,table,sizeof table));
    assert(!exo_efi_protocol_add(&s,8,exo_efi_text_out_guid,BASE));
    str(512,"Hello\r\nUEFI");
    uint64_t a[5]={BASE,BASE+512,0,0,0};
    assert(!exo_text_dispatch(&t,EXO_TEXT_TEST,a)&&t.row==0&&t.col==0);
    assert(!exo_efi_call_put(&s.memory,BASE+0x808,BASE+0x1000,8));
    struct exo_efi_amd64_regs cpu={methods[1],BASE+0x808,99,BASE,BASE+512,0,0};
    assert(exo_efi_route_call(&traps,0x200000,&g,&cpu,exo_efi_services_dispatch,&s)==1&&!cpu.rax);
    assert(t.cells[0]=='H'&&t.cells[4]=='o'&&t.cells[80]=='U'&&t.row==1&&t.col==4);
    str(512,"X");ram[514]=0x80;ram[515]=0;
    assert(exo_text_dispatch(&t,EXO_TEXT_OUTPUT,a)==EXO_EFI_UNSUPPORTED&&t.col==4);
    a[1]=0x1e;assert(!exo_text_dispatch(&t,EXO_TEXT_SET_ATTRIBUTE,a));
    a[1]=0;a[2]=24;assert(!exo_text_dispatch(&t,EXO_TEXT_CURSOR,a));
    str(512,"Z\r\n");a[1]=BASE+512;
    assert(!exo_text_dispatch(&t,EXO_TEXT_OUTPUT,a)&&t.row==24&&t.col==0);
    assert(t.cells[23*80]=='Z'&&t.attributes[23*80]==0x1e&&t.cells[24*80]==' ');
    a[1]=0;a[2]=BASE+640;a[3]=BASE+648;
    assert(!exo_text_dispatch(&t,EXO_TEXT_QUERY,a)&&ram[640]==80&&ram[648]==25);
    assert(!exo_text_dispatch(&t,EXO_TEXT_CLEAR,a)&&t.row==0&&t.cells[0]==' ');
    assert(!exo_efi_exit(&m,m.key)&&exo_text_dispatch(&t,EXO_TEXT_CLEAR,a)==EXO_EFI_UNSUPPORTED);
    puts("EFI text output grid, scroll and method routing PASS");return 0;
}
