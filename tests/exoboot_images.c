/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/storage/segmented.h"
#include "../exoboot/storage/image_path.h"
struct mem { unsigned char bytes[1536]; int fail,flushes,flush_fail; };
static int rd(void *c,uint64_t o,void *b,size_t n)
{struct mem*m=c;if(m->fail)return -1;assert(o<=sizeof m->bytes&&n<=sizeof m->bytes-o);memcpy(b,m->bytes+o,n);return 0;}
static int wr(void *c,uint64_t o,const void *b,size_t n)
{struct mem*m=c;if(m->fail)return -1;assert(o<=sizeof m->bytes&&n<=sizeof m->bytes-o);memcpy(m->bytes+o,b,n);return 0;}
static int fl(void *c){struct mem*m=c;m->flushes++;return m->flush_fail;}
int main(void)
{
    struct mem m[3]={0};
    const struct exo_block_ops ops={rd,wr,fl};
    struct exo_block p[]={{&ops,&m[0],1,512,0},{&ops,&m[1],3,512,0},{&ops,&m[2],2,512,0}};
    struct exo_segments s={0};struct exo_block b={0};
    unsigned char src[3072],dst[3072];for(size_t i=0;i<sizeof src;i++)src[i]=(unsigned char)(i/512+1);
    assert(exo_segments_attach(&s,&b,p,3,1)==0 && b.sectors==6);
    assert(exo_block_write(&b,0,6,src,sizeof src)==0);
    assert(m[0].bytes[0]==1&&m[1].bytes[0]==2&&m[1].bytes[1024]==4&&m[2].bytes[0]==5);
    assert(exo_block_read(&b,0,6,dst,sizeof dst)==0&&!memcmp(src,dst,sizeof src));
    assert(exo_block_read(&b,3,2,dst,sizeof dst)==0&&dst[0]==4&&dst[512]==5);
    assert(exo_block_read(&b,5,2,dst,sizeof dst)==EXO_BLK_RANGE);
    m[1].fail=1;assert(exo_block_read(&b,0,2,dst,sizeof dst)==EXO_BLK_IO);m[1].fail=0;
    m[0].flush_fail=1;assert(exo_block_flush(&b)==EXO_BLK_IO);
    assert(m[0].flushes==1&&m[1].flushes==1&&m[2].flushes==1);
    p[2].readonly=1;assert(exo_segments_attach(&s,&b,p,3,1)==EXO_BLK_READONLY);
    assert(exo_segments_attach(&s,&b,p,3,0)==0&&b.readonly);
    assert(exo_block_write(&b,0,1,src,sizeof src)==EXO_BLK_READONLY);
    p[2].sector_size=4096;assert(exo_segments_attach(&s,&b,p,3,0)==EXO_BLK_INVALID);
    p[2].sector_size=512;p[0].sectors=UINT64_MAX/512;
    assert(exo_segments_attach(&s,&b,p,3,0)==EXO_BLK_RANGE);
    assert(exo_image_path("exoboot/disks/arch.img")==EXO_IMAGE_RAW);
    assert(exo_image_path("exoboot/iso/windows-10.iso")==EXO_IMAGE_ISO);
    assert(exo_image_path("exoboot/disks/a.qcow2")==EXO_IMAGE_QCOW2);
    assert(exo_image_path("exoboot/disks/a.vhdx")==EXO_IMAGE_VHDX);
    const char *bad[]={NULL,"","/exoboot/disks/a.img","exoboot/disks/../a.img","exoboot/disks/a/b.img","exoboot/disks/a\\b.img","exoboot/disks/a.iso","exoboot/iso/a.img","exoboot/disks/.img","exoboot/disks/a.img.","exoboot/disks/a:1.img"};
    for(size_t i=0;i<sizeof bad/sizeof bad[0];i++)assert(!exo_image_path(bad[i]));
    puts("Segmented images and path contract PASS");return 0;
}
