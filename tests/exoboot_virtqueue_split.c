/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/virtqueue_split.h"
#define BASE 0x1000u
#define DESC BASE
#define AVAIL (BASE+1024)
#define USED (BASE+1280)
#define DATA (BASE+2048)
static unsigned char ram[8192],out[4096],old[8192];
static struct exo_gmem_region region={BASE,sizeof ram,ram,3};
static struct exo_gmem mem={&region,1};
static struct vq_split q;
static unsigned char *at(uint64_t a){return ram+(size_t)(a-BASE);}
static void descriptor(unsigned i,uint64_t addr,uint32_t n,unsigned flags,unsigned next)
{
    unsigned char *p=at(DESC)+16*i;
    vq_put32(p,(uint32_t)addr);vq_put32(p+4,(uint32_t)(addr>>32));
    vq_put32(p+8,n);vq_put16(p+12,(uint16_t)flags);vq_put16(p+14,(uint16_t)next);
}
static void setup(unsigned size)
{
    memset(ram,0,sizeof ram);memset(&q,0,sizeof q);
    assert(vq_init(&q,&mem,size,DESC,AVAIL,USED,7));
}
static void post(unsigned head)
{
    vq_put16(at(AVAIL)+4+2*(q.last_avail&(q.size-1)),(uint16_t)head);
    vq_put16(at(AVAIL)+2,(uint16_t)(q.last_avail+1));
}
static void invalid_tx(void)
{
    size_t n=999;struct vq_split before=q;
    memset(out,0x5a,sizeof out);memcpy(old,ram,sizeof ram);
    assert(vq_tx(&q,7,out,sizeof out,&n)==VQ_INVALID);
    assert(n==999&&!memcmp(&q,&before,sizeof q)&&!memcmp(old,ram,sizeof ram));
    for(size_t i=0;i<sizeof out;i++)assert(out[i]==0x5a);
}
int main(void)
{
    unsigned cases=0;size_t n=999;
    setup(8);assert(vq_tx(&q,7,out,sizeof out,&n)==VQ_EMPTY);
    assert(vq_tx(&q,8,out,sizeof out,&n)==VQ_INVALID);
    descriptor(3,DATA,3,VQ_NEXT,7);descriptor(7,DATA+32,5,0,0);
    memcpy(at(DATA),"abc",3);memcpy(at(DATA+32),"defgh",5);post(3);
    assert(vq_tx(&q,7,out,7,&n)==VQ_SHORT&&n==999&&q.last_used==0);
    assert(vq_tx(&q,7,out,sizeof out,&n)==VQ_OK&&n==8&&!memcmp(out,"abcdefgh",8));
    assert(vq_le32(at(USED)+4)==3&&vq_le32(at(USED)+8)==0&&vq_le16(at(USED)+2)==1);cases+=4;
    setup(8);descriptor(0,DATA,3,VQ_WRITE|VQ_NEXT,1);descriptor(1,DATA+32,8,VQ_WRITE,0);post(0);
    memset(at(DATA),0xa5,64);memcpy(old,ram,sizeof ram);
    assert(vq_rx(&q,7,(const unsigned char *)"abcdefghijkl",12)==VQ_SHORT);
    assert(!memcmp(old,ram,sizeof ram));
    assert(vq_rx(&q,7,(const unsigned char *)"abcdef",6)==VQ_OK);
    assert(!memcmp(at(DATA),"abc",3)&&!memcmp(at(DATA+32),"def",3)&&at(DATA+35)[0]==0xa5);
    assert(vq_le32(at(USED)+8)==6);cases+=2;
    for(unsigned flags=0;flags<65536;flags++){
        setup(2);descriptor(0,DATA,16,flags,1);descriptor(1,DATA+32,16,0,0);post(0);
        if(flags<=1)assert(vq_tx(&q,7,out,sizeof out,&n)==VQ_OK);
        else invalid_tx();
        cases++;
    }
    const uint64_t badaddr[]={DESC,AVAIL,USED,BASE-1,BASE+sizeof ram-8,UINT64_MAX-7};
    for(unsigned i=0;i<sizeof badaddr/sizeof badaddr[0];i++){
        setup(8);descriptor(0,badaddr[i],16,0,0);post(0);invalid_tx();cases++;
    }
    setup(8);descriptor(0,DATA,16,VQ_NEXT,0);post(0);invalid_tx();cases++;
    setup(8);descriptor(0,DATA,16,VQ_NEXT,1);descriptor(1,DATA+8,16,0,0);post(0);invalid_tx();cases++;
    setup(8);descriptor(0,DATA,4097,0,0);post(0);invalid_tx();cases++;
    setup(8);descriptor(0,DATA,0,0,0);post(0);invalid_tx();cases++;
    setup(8);descriptor(0,DATA,16,VQ_NEXT,8);post(0);invalid_tx();cases++;
    setup(8);post(8);invalid_tx();cases++;
    setup(8);vq_put16(at(AVAIL)+2,9);invalid_tx();cases++;
    setup(8);vq_put16(at(USED)+2,1);invalid_tx();cases++;
    setup(64);
    for(unsigned i=0;i<64;i++){descriptor(i,DATA+i*16,16,i<63?VQ_NEXT:0,i+1);}
    post(0);assert(vq_tx(&q,7,out,sizeof out,&n)==VQ_OK&&n==1024);cases++;
    setup(8);q.last_avail=q.last_used=65535;vq_put16(at(USED)+2,65535);
    descriptor(0,DATA,16,0,0);post(0);
    assert(vq_tx(&q,7,out,sizeof out,&n)==VQ_OK&&q.last_avail==0&&q.last_used==0);cases++;
    setup(8);
    assert(!vq_init(&q,&mem,3,DESC,AVAIL,USED,8));
    assert(!vq_init(&q,&mem,8,DESC,DESC+16,USED,8));
    assert(!vq_init(&q,&mem,8,DESC+1,AVAIL,USED,8));
    assert(q.generation==7);cases+=3;
    unsigned char readbuf[16]={0};
    struct exo_gmem_region split[]={{BASE,2048,ram,3},{DATA,16,readbuf,1}};
    struct exo_gmem m={split,2};
    memset(ram,0,sizeof ram);assert(vq_init(&q,&m,8,DESC,AVAIL,USED,7));
    descriptor(0,DATA,16,VQ_WRITE,0);post(0);
    assert(vq_rx(&q,7,(const unsigned char *)"x",1)==VQ_INVALID&&!readbuf[0]);cases++;
    printf("Split virtqueue: %u cases PASS\n",cases);
}
