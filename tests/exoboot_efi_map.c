/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_map.h"
static unsigned char file[2048],image[16384];
static void le(unsigned char *p,uint32_t v,unsigned n)
{for(unsigned i=0;i<n;i++)p[i]=(unsigned char)(v>>(i*8));}
static void setup(void)
{
    memset(file,0,sizeof file);file[0]='M';file[1]='Z';le(file+60,64,4);
    memcpy(file+64,"PE\0\0",4);unsigned char *c=file+68,*o=c+20,*s=o+240;
    le(c,EXO_PE_X64,2);le(c+2,3,2);le(c+16,240,2);le(c+18,2,2);
    le(o,0x20b,2);le(o+16,4096,4);le(o+24,0x400000,4);
    le(o+32,4096,4);le(o+36,512,4);le(o+56,16384,4);le(o+60,512,4);
    le(o+68,10,2);le(o+108,16,4);le(o+152,12288,4);le(o+156,12,4);
    for(unsigned i=0;i<3;i++){
        unsigned char *a=s+40*i;le(a+8,1024,4);le(a+12,4096*(i+1),4);
        le(a+16,512,4);le(a+20,512*(i+1),4);le(a+36,i?0x40000040:0x60000020,4);
    }
    file[512]=0xc3;exo_pe_put64(file+1024,0x401234);
    le(file+1536,8192,4);le(file+1540,12,4);le(file+1544,0xa000,2);
}
int main(void)
{
    uint64_t entry=0;setup();memset(image,0xaa,sizeof image);
    assert(!exo_efi_map(file,sizeof file,EXO_PE_X64,0x400000,image,sizeof image,&entry));
    assert(entry==0x401000&&image[4096]==0xc3&&image[4608]==0&&exo_pe_u64(image+8192)==0x401234);
    assert(!exo_efi_map(file,sizeof file,EXO_PE_X64,0x500000,image,sizeof image,&entry));
    assert(entry==0x501000&&exo_pe_u64(image+8192)==0x501234);
    assert(!exo_efi_map(file,sizeof file,EXO_PE_X64,0x300000,image,sizeof image,&entry));
    assert(exo_pe_u64(image+8192)==0x301234);
    le(file+1546,0xa004,2);assert(exo_efi_map(file,sizeof file,EXO_PE_X64,0x500000,image,sizeof image,&entry)==-1);
    setup();le(file+1536,12288,4);assert(exo_efi_map(file,sizeof file,EXO_PE_X64,0x500000,image,sizeof image,&entry)==-1);
    setup();le(file+1544,0x3000,2);assert(exo_efi_map(file,sizeof file,EXO_PE_X64,0x500000,image,sizeof image,&entry)==-1);
    setup();assert(exo_efi_map(file,sizeof file,EXO_PE_X64,0x500000,image,4096,&entry)==-1);
    setup();le(file+88+120,8192,4);assert(exo_efi_map(file,sizeof file,EXO_PE_X64,0x400000,image,sizeof image,&entry)==-1);
    setup();le(file+88+120,8192+32,4);le(file+88+124,24,4);
    assert(!exo_efi_map(file,sizeof file,EXO_PE_X64,0x400000,image,sizeof image,&entry));
    file[1024+32]=1;
    assert(exo_efi_map(file,sizeof file,EXO_PE_X64,0x400000,image,sizeof image,&entry)==-1);
    file[1024+32]=0;le(file+88+120,8192+500,4);
    assert(exo_efi_map(file,sizeof file,EXO_PE_X64,0x400000,image,sizeof image,&entry)==-1);
    setup();le(file+88+24,0,4);le(file+88+152,0,4);le(file+88+156,0,4);
    assert(exo_efi_map(file,sizeof file,EXO_PE_X64,0x500000,image,sizeof image,&entry)==-1);
    assert(!exo_efi_map_policy(file,sizeof file,EXO_PE_X64,0x500000,image,sizeof image,&entry,1));
    assert(entry==0x501000&&image[4096]==0xc3&&exo_pe_u64(image+8192)==0x401234);
    assert(exo_efi_map_policy(file,sizeof file,EXO_PE_X64,0x500000,image,sizeof image,&entry,2)==-1);
    le(file+68+18,3,2);
    assert(exo_efi_map_policy(file,sizeof file,EXO_PE_X64,0x500000,image,sizeof image,&entry,1)==-1);
    le(file+68+18,2,2);le(file+88+24,0x400000,4);
    assert(exo_efi_map_policy(file,sizeof file,EXO_PE_X64,0x500000,image,sizeof image,&entry,1)==-1);
    puts("EFI PE staging, DIR64 relocation and explicit PIC policy PASS");return 0;
}
