/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/core/virtual_media.h"
struct mem { unsigned char bytes[4096]; unsigned writes,flushes,fail; };
static int rd(void *c,uint64_t o,void *p,size_t n)
{struct mem*m=c;assert(o<=sizeof m->bytes&&n<=sizeof m->bytes-o);memcpy(p,m->bytes+o,n);return 0;}
static int wr(void *c,uint64_t o,const void *p,size_t n)
{struct mem*m=c;assert(o<=sizeof m->bytes&&n<=sizeof m->bytes-o);memcpy(m->bytes+o,p,n);m->writes++;return 0;}
static int fl(void *c){struct mem*m=c;m->flushes++;return m->fail;}
int main(void)
{
    struct mem disk={0},iso={0};memset(iso.bytes,0x42,sizeof iso.bytes);
    const struct exo_block_ops ops={rd,wr,fl};
    struct exo_block d={&ops,&disk,8,512,0},i={&ops,&iso,2,2048,1};
    struct exo_media_bus bus={0};struct exo_media_geometry g;
    unsigned char buf[2048];memset(buf,0xa5,sizeof buf);
    assert(exo_media_geometry(&bus,0,&g)==EXO_BLK_UNSUPPORTED);
    assert(exo_media_attach(&bus,1,&d)==EXO_BLK_INVALID);
    assert(!exo_media_attach(&bus,0,&d)&&!exo_media_attach(&bus,1,&i));
    assert(exo_media_attach(&bus,0,&d)==EXO_BLK_INVALID);
    assert(!exo_media_geometry(&bus,0,&g)&&g.sectors==8&&!g.readonly);
    assert(!exo_media_geometry(&bus,1,&g)&&g.sector_size==2048&&g.readonly);
    assert(!exo_media_io(&bus,0,EXO_MEDIA_WRITE,7,1,buf,sizeof buf)&&disk.writes==1);
    assert(exo_media_io(&bus,0,EXO_MEDIA_WRITE,8,1,buf,sizeof buf)==EXO_BLK_RANGE);
    assert(exo_media_io(&bus,1,EXO_MEDIA_WRITE,0,1,buf,sizeof buf)==EXO_BLK_READONLY&&!iso.writes);
    assert(!exo_media_io(&bus,1,EXO_MEDIA_READ,1,1,buf,sizeof buf)&&buf[0]==0x42);
    assert(exo_media_io(&bus,0,EXO_MEDIA_FLUSH,0,1,0,0)==EXO_BLK_INVALID);
    disk.fail=1;assert(exo_media_detach(&bus,0)==EXO_BLK_IO&&bus.slots[0]==&d);
    disk.fail=0;assert(!exo_media_detach(&bus,0)&&!bus.slots[0]&&disk.flushes==2);
    assert(!exo_media_detach(&bus,1)&&!iso.flushes);
    puts("Virtual disk and optical service PASS");return 0;
}
