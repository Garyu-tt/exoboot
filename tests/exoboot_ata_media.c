/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/ata_media.h"
struct mem { unsigned char bytes[4096]; unsigned reads,writes,flushes,fail; };
static int rd(void *c,uint64_t o,void *p,size_t n)
{struct mem*m=c;assert(o<=sizeof m->bytes&&n<=sizeof m->bytes-o);m->reads++;if(m->fail)return -1;memcpy(p,m->bytes+o,n);return 0;}
static int wr(void *c,uint64_t o,const void *p,size_t n)
{struct mem*m=c;assert(o<=sizeof m->bytes&&n<=sizeof m->bytes-o);m->writes++;if(m->fail)return -1;memcpy(m->bytes+o,p,n);return 0;}
static int fl(void *c){struct mem*m=c;m->flushes++;return m->fail;}
static unsigned word(const unsigned char *p,unsigned i){return p[i*2]|((unsigned)p[i*2+1]<<8);}
int main(void)
{
    struct mem m={0};const struct exo_block_ops ops={rd,wr,fl};
    struct exo_block d={&ops,&m,8,512,0};
    struct exo_media_bus bus={0};unsigned char buf[1024];
    assert(exo_ata_execute(&bus,EXO_ATA_ID,0,0,buf,sizeof buf)==EXO_ATA_ABRT);
    assert(!exo_media_attach(&bus,EXO_MEDIA_SYSTEM,&d));
    assert(!exo_ata_execute(&bus,EXO_ATA_ID,0,0,buf,sizeof buf));
    assert(word(buf,49)==512&&word(buf,60)==8&&word(buf,100)==8);
    assert(buf[510]==0xa5);unsigned sum=0;for(unsigned i=0;i<512;i++)sum+=buf[i];assert(!(sum&255));
    assert(!m.reads&&!m.writes);
    memset(buf,0x5a,sizeof buf);
    assert(!exo_ata_execute(&bus,EXO_ATA_WRITE_EXT,6,2,buf,sizeof buf)&&m.writes==1);
    memset(buf,0,sizeof buf);
    assert(!exo_ata_execute(&bus,EXO_ATA_READ,6,2,buf,sizeof buf)&&m.reads==1);
    for(unsigned i=0;i<sizeof buf;i++)assert(buf[i]==0x5a);
    assert(exo_ata_execute(&bus,EXO_ATA_READ,7,2,buf,sizeof buf)==EXO_ATA_IDNF);
    assert(exo_ata_execute(&bus,EXO_ATA_READ,0,0,buf,sizeof buf)==EXO_ATA_IDNF);
    assert(exo_ata_execute(&bus,EXO_ATA_READ,0,256,buf,sizeof buf)==EXO_ATA_ABRT);
    assert(exo_ata_execute(&bus,EXO_ATA_READ_EXT,0,2,buf,512)==EXO_ATA_ABRT);
    assert(exo_ata_execute(&bus,0xff,0,1,buf,sizeof buf)==EXO_ATA_ABRT);
    assert(m.reads==1);
    assert(!exo_ata_execute(&bus,EXO_ATA_FLUSH_EXT,0,0,0,0)&&m.flushes==1);
    m.fail=1;assert(exo_ata_execute(&bus,EXO_ATA_READ,0,1,buf,sizeof buf)==EXO_ATA_UNC);
    assert(exo_ata_execute(&bus,EXO_ATA_FLUSH,0,0,0,0)==EXO_ATA_UNC);m.fail=0;
    d.readonly=1;assert(exo_ata_execute(&bus,EXO_ATA_WRITE,0,1,buf,sizeof buf)==EXO_ATA_ABRT&&m.writes==1);
    assert(!exo_ata_execute(&bus,EXO_ATA_FLUSH,0,0,0,0)&&m.flushes==2);
    struct exo_media_geometry g={UINT64_C(0x100000001),512,0};
    assert(!exo_ata_identify(&g,buf,sizeof buf)&&word(buf,60)==0xffff&&word(buf,61)==0x0fff&&word(buf,102)==1);
    g.sector_size=4096;assert(exo_ata_identify(&g,buf,sizeof buf)==EXO_ATA_ABRT);
    puts("ATA media command subset PASS");return 0;
}
