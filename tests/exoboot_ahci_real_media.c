/* SPDX-License-Identifier: GPL-2.0-only */
#define _FILE_OFFSET_BITS 64
#include <assert.h>
#include <stdio.h>
#include <sys/types.h>
#include "../exoboot/storage/ahci_dual.h"
#include "../exoboot/storage/qcow2_ro.h"
static unsigned char ram[32768],bounce[4096],qcbuf[512];
static int rd(void *c,uint64_t off,void *p,size_t n)
{return off>INT64_MAX||fseeko(c,(off_t)off,SEEK_SET)||fread(p,1,n,c)!=n;}
static int attach_file(struct exo_block *b,FILE *f,unsigned sector)
{
    static const struct exo_block_ops ops={rd,0,0};
    if(!f||fseeko(f,0,SEEK_END))return -1;
    off_t n=ftello(f);if(n<=0||n%sector)return -1;
    *b=(struct exo_block){&ops,f,(uint64_t)n/sector,sector,1};return 0;
}
static void w(struct exo_hba_dual *h,struct exo_pci_ahci *p,unsigned off,uint32_t v)
{assert(!exo_dual_mmio(h,p,p->bar5+off,4,1,&v));}
static void setup(unsigned optical,unsigned lba)
{
    unsigned h=optical?2048:1024,t=optical?8192:4096;
    memset(ram+h,0,32);memset(ram+t,0,256);
    exo_ahci_put32(ram+h,(optical?0x25:5)|(1u<<16));exo_ahci_put32(ram+h+8,t);
    ram[t]=0x27;ram[t+1]=0x80;ram[t+2]=optical?0xa0:0x25;
    if(optical){ram[t+3]=1;ram[t+64]=0x28;exo_scsi_put32(ram+t+66,lba);ram[t+72]=1;}
    else{ram[t+7]=0x40;ram[t+4]=(unsigned char)lba;ram[t+5]=(unsigned char)(lba>>8);ram[t+12]=1;}
    exo_ahci_put32(ram+t+128,optical?20480:16384);
    exo_ahci_put32(ram+t+140,optical?2047:511);
}
int main(int argc,char **argv)
{
    if(argc!=4)return 1;
    FILE *raw=fopen(argv[1],"rb"),*qc=fopen(argv[2],"rb"),*iso=fopen(argv[3],"rb");
    struct exo_block rawb,qcb,isob,guest;struct exo_qcow2 q;
    assert(!attach_file(&rawb,raw,512)&&!attach_file(&qcb,qc,512)&&!attach_file(&isob,iso,2048));
    assert(!exo_qcow2_attach(&q,&guest,&qcb,qcbuf,sizeof qcbuf));
    assert(guest.sectors==rawb.sectors);
    struct exo_media_bus bus={0};assert(!exo_media_attach(&bus,0,&guest)&&!exo_media_attach(&bus,1,&isob));
    struct exo_gmem_region region={0,sizeof ram,ram,3};struct exo_gmem mem={&region,1};
    struct exo_hba_dual h;struct exo_pci_ahci p;
    assert(!exo_dual_init(&h,&mem,&bus,bounce,sizeof bounce));
    assert(!exo_pci_ahci_init(&p,1,2,0x100000)&&!exo_pci_write(&p,4,2,6));
    w(&h,&p,0x100,1024);w(&h,&p,0x108,3072);w(&h,&p,0x118,17);
    w(&h,&p,0x180,2048);w(&h,&p,0x188,3328);w(&h,&p,0x198,17);
    w(&h,&p,0x114,EXO_PX_EVENTS);w(&h,&p,0x194,EXO_PX_EVENTS);w(&h,&p,4,EXO_HBA_IE);
    unsigned char expected[2048];
    const unsigned sectors[]={0,1,127,128,2048};
    for(unsigned j=0;j<sizeof sectors/sizeof sectors[0];j++){
        unsigned lba=sectors[j];setup(0,lba);w(&h,&p,0x138,1);
        assert(exo_ahci_le32(ram+1028)==512);
        assert(!exo_block_read(&rawb,lba,1,expected,sizeof expected));
        assert(!memcmp(expected,ram+16384,512));
    }
    setup(1,16);w(&h,&p,0x1b8,1);
    assert(exo_ahci_le32(ram+2052)==2048);
    assert(!exo_block_read(&isob,16,1,expected,sizeof expected));
    assert(!memcmp(expected,ram+20480,2048)&&!memcmp(ram+20481,"CD001",5));
    assert(exo_dual_irq(&h,&p));
    w(&h,&p,0x110,UINT32_MAX);assert(exo_dual_irq(&h,&p));
    w(&h,&p,0x190,UINT32_MAX);assert(!exo_dual_irq(&h,&p));
    assert(!fclose(raw)&&!fclose(qc)&&!fclose(iso));
    puts("Real QCOW2 and ISO through AHCI MMIO PASS");return 0;
}
