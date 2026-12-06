/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_pe.h"
static unsigned char file[1536];
static void le(unsigned char *p,uint32_t v,unsigned n)
{for(unsigned i=0;i<n;i++)p[i]=(unsigned char)(v>>(i*8));}
static void setup(unsigned machine)
{
    memset(file,0,sizeof file);file[0]='M';file[1]='Z';le(file+60,64,4);
    memcpy(file+64,"PE\0\0",4);unsigned char *c=file+68,*o=c+20,*s=o+240;
    le(c,machine,2);le(c+2,2,2);le(c+16,240,2);le(c+18,2,2);
    le(o,0x20b,2);le(o+16,4096,4);le(o+24,0x400000,4);
    le(o+32,4096,4);le(o+36,512,4);le(o+56,12288,4);le(o+60,512,4);
    le(o+68,10,2);le(o+108,16,4);
    memcpy(s,".text",5);le(s+8,128,4);le(s+12,4096,4);le(s+16,512,4);
    le(s+20,512,4);le(s+36,0x60000020,4);
    s+=40;memcpy(s,".data",5);le(s+8,512,4);le(s+12,8192,4);le(s+16,512,4);
    le(s+20,1024,4);le(s+36,0xc0000040,4);
}
int main(void)
{
    struct exo_efi_pe_info q={0};unsigned char *o=file+88,*s=o+240;
    setup(EXO_PE_X64);
    assert(!exo_efi_pe_inspect(file,sizeof file,EXO_PE_X64,&q)&&q.sections==2&&q.entry_rva==4096);
    assert(exo_efi_pe_inspect(file,sizeof file,EXO_PE_ARM64,&q)==-1);
    assert(exo_efi_pe_inspect(file,100,EXO_PE_X64,&q)==-1);
    le(o+16,8192,4);assert(exo_efi_pe_inspect(file,sizeof file,EXO_PE_X64,&q)==-1&&q.entry_rva==4096);
    setup(EXO_PE_X64);le(s+40+12,4096,4);assert(exo_efi_pe_inspect(file,sizeof file,EXO_PE_X64,&q)==-1);
    setup(EXO_PE_X64);le(s+40+20,512,4);assert(exo_efi_pe_inspect(file,sizeof file,EXO_PE_X64,&q)==-1);
    setup(EXO_PE_X64);le(s+20,1536,4);assert(exo_efi_pe_inspect(file,sizeof file,EXO_PE_X64,&q)==-1);
    setup(EXO_PE_X64);le(o+68,11,2);assert(exo_efi_pe_inspect(file,sizeof file,EXO_PE_X64,&q)==-1);
    setup(EXO_PE_ARM64);assert(!exo_efi_pe_inspect(file,sizeof file,EXO_PE_ARM64,&q)&&q.machine==EXO_PE_ARM64);
    le(file+60,UINT32_MAX,4);assert(exo_efi_pe_inspect(file,sizeof file,EXO_PE_ARM64,&q)==-1);
    puts("EFI PE32+ metadata checks PASS");return 0;
}
