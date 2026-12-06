/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/ahci_atapi.h"
static unsigned char ram[8192],bounce[4096];
static unsigned reads;
static int rd(void *c,uint64_t off,void *p,size_t n)
{(void)c;assert(off<=8192&&n<=8192-off);reads++;memset(p,(int)(off/2048+1),n);return 0;}
static void setup(unsigned op,unsigned bytes,unsigned target)
{
    memset(ram,0,512);
    exo_ahci_put32(ram,0x25|(bytes?1u<<16:0));exo_ahci_put32(ram+8,128);
    ram[128]=0x27;ram[129]=0x80;ram[130]=0xa0;ram[131]=1;ram[192]=(unsigned char)op;
    if(bytes){exo_ahci_put32(ram+256,target);exo_ahci_put32(ram+268,bytes-1);}
}
int main(void)
{
    const struct exo_block_ops ops={rd,0,0};struct exo_block iso={&ops,0,4,2048,1};
    struct exo_media_bus bus={0};struct exo_scsi_sense sense={0};
    struct exo_gmem_region reg={0,sizeof ram,ram,3};struct exo_gmem mem={&reg,1};
    unsigned char status[20];size_t used;
    setup(0x12,64,1024);ram[196]=64;memset(ram+1024,0xcc,64);
    assert(!exo_atapi_command(&mem,&bus,&sense,0,bounce,sizeof bounce,status,&used));
    assert(used==36&&ram[1024]==5&&ram[1060]==0xcc&&exo_ahci_le32(ram+4)==36);
    setup(0,0,0);assert(exo_atapi_command(&mem,&bus,&sense,0,bounce,sizeof bounce,status,&used)>0&&sense.asc==0x3a);
    setup(3,18,1024);ram[196]=18;assert(!exo_atapi_command(&mem,&bus,&sense,0,bounce,sizeof bounce,status,&used)&&ram[1036]==0x3a);
    assert(!exo_media_attach(&bus,1,&iso));
    setup(0x28,2048,2048);ram[197]=1;ram[200]=1;
    assert(!exo_atapi_command(&mem,&bus,&sense,0,bounce,sizeof bounce,status,&used)&&used==2048&&reads==1&&ram[2048]==2);
    setup(0x28,2048,128);ram[200]=1;
    assert(exo_atapi_command(&mem,&bus,&sense,0,bounce,sizeof bounce,status,&used)==-1&&reads==1);
    setup(0x2a,0,0);assert(exo_atapi_command(&mem,&bus,&sense,0,bounce,sizeof bounce,status,&used)>0&&sense.key==5&&reads==1);
    setup(0,512,1024);exo_ahci_put32(ram,5|(1u<<16));ram[130]=0xa1;ram[131]=0;
    assert(!exo_atapi_command(&mem,&bus,&sense,0,bounce,sizeof bounce,status,&used)&&used==512&&ram[1025]==0x85);
    puts("AHCI ATAPI command path PASS");return 0;
}
