/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/ahci_command.h"
static unsigned char ram[8192],disk[4096],bounce[1024];
static unsigned reads,writes,flushes,fail;
static int rd(void *c,uint64_t o,void *p,size_t n)
{(void)c;assert(o<=sizeof disk&&n<=sizeof disk-o);reads++;if(fail)return -1;memcpy(p,disk+o,n);return 0;}
static int wr(void *c,uint64_t o,const void *p,size_t n)
{(void)c;assert(o<=sizeof disk&&n<=sizeof disk-o);writes++;if(fail)return -1;memcpy(disk+o,p,n);return 0;}
static int fl(void *c){(void)c;flushes++;return 0;}
static void setup(unsigned cmd,unsigned w,unsigned count)
{
    memset(ram,0,512);
    exo_ahci_put32(ram,5|(w?64:0)|(count<<16));
    exo_ahci_put32(ram+8,128);
    ram[128]=0x27;ram[129]=0x80;ram[130]=(unsigned char)cmd;ram[135]=0x40;ram[140]=2;
    if(count){
        exo_ahci_put32(ram+256,1024);exo_ahci_put32(ram+268,511);
        exo_ahci_put32(ram+272,4096);exo_ahci_put32(ram+284,0x800001ff);
    }
}
int main(void)
{
    const struct exo_block_ops ops={rd,wr,fl};struct exo_block d={&ops,0,8,512,0};
    struct exo_media_bus bus={0};assert(!exo_media_attach(&bus,0,&d));
    struct exo_gmem_region reg={0,sizeof ram,ram,3};struct exo_gmem mem={&reg,1};
    unsigned char status[20];size_t used;
    memset(ram+1024,0xa5,512);memset(ram+4096,0x5a,512);
    setup(0x35,1,2);
    assert(!exo_ahci_command(&mem,&bus,0,bounce,sizeof bounce,status,&used)&&used==1024&&writes==1);
    assert(disk[0]==0xa5&&disk[512]==0x5a&&exo_ahci_le32(ram+4)==1024);
    setup(0x25,0,2);memset(ram+1024,0,512);memset(ram+4096,0,512);
    assert(!exo_ahci_command(&mem,&bus,0,bounce,sizeof bounce,status,&used)&&reads==1&&used==1024);
    assert(ram[1024]==0xa5&&ram[4096]==0x5a);
    setup(0x25,0,2);exo_ahci_put32(ram+272,8192);
    assert(exo_ahci_command(&mem,&bus,0,bounce,sizeof bounce,status,&used)==-1&&reads==1&&!used);
    setup(0x25,0,2);exo_ahci_put32(ram+272,1024);
    assert(exo_ahci_command(&mem,&bus,0,bounce,sizeof bounce,status,&used)==-1&&reads==1);
    setup(0x25,0,2);exo_ahci_put32(ram+256,128);
    assert(exo_ahci_command(&mem,&bus,0,bounce,sizeof bounce,status,&used)==-1&&reads==1);
    setup(0x25,0,2);exo_ahci_put32(ram+284,510);
    assert(exo_ahci_command(&mem,&bus,0,bounce,sizeof bounce,status,&used)==-1&&reads==1);
    setup(0x25,0,2);assert(exo_ahci_command(&mem,&bus,0,bounce,512,status,&used)==-1&&reads==1);
    fail=1;assert(exo_ahci_command(&mem,&bus,0,bounce,sizeof bounce,status,&used)==EXO_ATA_UNC&&!used&&reads==2&&exo_ahci_le32(ram+4)==0);fail=0;
    setup(0xea,0,0);assert(!exo_ahci_command(&mem,&bus,0,NULL,0,status,&used)&&flushes==1&&!used);
    setup(0xec,0,1);assert(!exo_ahci_command(&mem,&bus,0,bounce,sizeof bounce,status,&used)&&used==512);
    puts("AHCI PRDT and command execution PASS");return 0;
}
