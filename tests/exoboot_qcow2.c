/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/storage/qcow2_ro.h"
static unsigned char image[4096];
static int rd(void *c,uint64_t off,void *p,size_t n)
{(void)c;assert(off<=sizeof image&&n<=sizeof image-off);memcpy(p,image+off,n);return 0;}
static void be(unsigned char *p,uint64_t v,unsigned n)
{while(n){p[--n]=(unsigned char)v;v>>=8;}}
int main(void)
{
    be(image,0x514649fb,4);be(image+4,3,4);be(image+20,9,4);
    be(image+24,2048,8);be(image+36,1,4);be(image+40,512,8);
    be(image+48,1024,8);be(image+56,1,4);be(image+96,4,4);be(image+100,104,4);
    be(image+512,1536|EXO_QC_COPIED,8);
    be(image+1536,2048|EXO_QC_COPIED,8);be(image+1544,1,8);
    be(image+1560,2560,8);memset(image+2048,0xa5,512);memset(image+2560,0x5a,512);
    const struct exo_block_ops ops={rd,0,0};
    struct exo_block src={&ops,0,8,512,1},out={0};
    struct exo_qcow2 q={0};unsigned char scratch[512],buf[2048];
    assert(!exo_qcow2_attach(&q,&out,&src,scratch,sizeof scratch));
    assert(out.readonly&&out.sectors==4);
    assert(!exo_block_read(&out,0,4,buf,sizeof buf));
    for(unsigned i=0;i<2048;i++)assert(buf[i]==(i<512?0xa5:i<1536?0:0x5a));
    assert(exo_block_write(&out,0,1,buf,sizeof buf)==EXO_BLK_READONLY);
    assert(exo_block_read(&out,4,1,buf,sizeof buf)==EXO_BLK_RANGE);
    be(image+1536,UINT64_C(1)<<62,8);assert(exo_block_read(&out,0,1,buf,sizeof buf)==EXO_BLK_IO);
    be(image+1536,512,8);assert(exo_block_read(&out,0,1,buf,sizeof buf)==EXO_BLK_IO);
    be(image+1536,4096,8);assert(exo_block_read(&out,0,1,buf,sizeof buf)==EXO_BLK_IO);
    image[79]=1;assert(exo_qcow2_attach(&q,&out,&src,scratch,sizeof scratch)==EXO_BLK_UNSUPPORTED);image[79]=0;
    image[15]=1;assert(exo_qcow2_attach(&q,&out,&src,scratch,sizeof scratch)==EXO_BLK_UNSUPPORTED);image[15]=0;
    be(image+40,1024,8);assert(exo_qcow2_attach(&q,&out,&src,scratch,sizeof scratch)==EXO_BLK_INVALID);
    be(image+40,512,8);src.readonly=0;assert(exo_qcow2_attach(&q,&out,&src,scratch,sizeof scratch)==EXO_BLK_INVALID);
    puts("QCOW2 standalone read-only subset PASS");return 0;
}
