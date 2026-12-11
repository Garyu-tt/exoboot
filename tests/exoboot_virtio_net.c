/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/virtio_net.h"
#define BASE 0x1000u
#define DATA (BASE+4096)
static unsigned char ram[16384],snapshot[16384],frame[VN_MAX_FRAME],received[VN_MAX_FRAME];
static struct exo_gmem_region region={BASE,sizeof ram,ram,3};
static struct exo_gmem mem={&region,1};
static const struct vn_layout rx={8,BASE,BASE+128,BASE+160};
static const struct vn_layout tx={8,BASE+256,BASE+384,BASE+416};
static struct vn_device dev;
static unsigned calls,accept;
static size_t got;
static unsigned char *at(uint64_t a){return ram+(size_t)(a-BASE);}
static void desc(struct vn_layout l,unsigned i,uint64_t addr,unsigned n,unsigned flags,unsigned next)
{
    unsigned char *p=at(l.desc)+16*i;
    vq_put32(p,(uint32_t)addr);vq_put32(p+4,(uint32_t)(addr>>32));
    vq_put32(p+8,n);vq_put16(p+12,(uint16_t)flags);vq_put16(p+14,(uint16_t)next);
}
static void post(struct vn_layout l,unsigned head)
{vq_put16(at(l.avail)+4,(uint16_t)head);vq_put16(at(l.avail)+2,1);}
static void setup(void)
{
    memset(ram,0,sizeof ram);calls=got=0;accept=1;
    assert(vn_init(&dev,&mem,rx,tx,7));
}
static int sink(void *ctx,const unsigned char *b,size_t n)
{
    assert(ctx==&dev);calls++;
    if(!accept)return 0;
    assert(n<=sizeof received);memcpy(received,b,n);got=n;return 1;
}
static void unchanged(enum vn_result result)
{
    memcpy(snapshot,ram,sizeof ram);unsigned before=calls;
    assert(vn_tx(&dev,7,sink,&dev)==result);
    assert(!memcmp(snapshot,ram,sizeof ram));
    assert(calls==before+(result==VN_BUSY));
}
int main(void)
{
    unsigned cases=0;
    for(unsigned i=0;i<sizeof frame;i++)frame[i]=(unsigned char)(i*31u);
    for(unsigned len=VN_MIN_FRAME;len<=VN_MAX_FRAME;len++){
        setup();desc(tx,0,DATA,7,VQ_NEXT,1);desc(tx,1,DATA+64,VN_HDR+len-7,0,0);
        /* Header split between descriptors. Unused TX hints ignored. */
        at(DATA)[2]=91;at(DATA+64)[3]=255;
        memcpy(at(DATA+64)+5,frame,len);post(tx,0);
        assert(vn_tx(&dev,7,sink,&dev)==VN_OK&&got==len&&calls==1);
        assert(!memcmp(received,frame,len)&&vq_le32(at(tx.used)+8)==0);
        desc(rx,0,DATA+2048,5,VQ_WRITE|VQ_NEXT,1);
        desc(rx,1,DATA+2112,VN_HDR+len-5+1,VQ_WRITE,0);
        memset(at(DATA+2048),0xa5,5);memset(at(DATA+2112),0xa5,VN_HDR+len-5+1);
        post(rx,0);assert(vn_rx(&dev,7,received,got)==VN_OK);
        for(unsigned i=0;i<5;i++)assert(!at(DATA+2048)[i]);
        for(unsigned i=0;i<7;i++)assert(at(DATA+2112)[i]==(i==5?1:0));
        assert(!memcmp(at(DATA+2112)+7,frame,len));
        assert(at(DATA+2112)[7+len]==0xa5&&vq_le32(at(rx.used)+8)==VN_HDR+len);
        cases++;
    }
    for(unsigned bits=0;bits<65536;bits++){
        setup();desc(tx,0,DATA,VN_HDR+14,0,0);post(tx,0);vq_put16(at(DATA),(uint16_t)bits);
        if(bits==0)assert(vn_tx(&dev,7,sink,&dev)==VN_OK);
        else unchanged(VN_INVALID);
        cases++;
    }
    setup();assert(vn_tx(&dev,7,sink,&dev)==VN_EMPTY);assert(vn_rx(&dev,7,frame,14)==VN_EMPTY);
    desc(tx,0,DATA,VN_HDR+14,0,0);post(tx,0);accept=0;unchanged(VN_BUSY);
    accept=1;assert(vn_tx(&dev,7,sink,&dev)==VN_OK&&calls==2);cases++;
    setup();desc(rx,0,DATA,VN_HDR+13,VQ_WRITE,0);post(rx,0);memcpy(snapshot,ram,sizeof ram);
    assert(vn_rx(&dev,7,frame,14)==VN_SHORT&&!memcmp(snapshot,ram,sizeof ram));cases++;
    const uint64_t reserved[]={rx.desc,rx.avail,rx.used};
    for(unsigned i=0;i<3;i++){setup();desc(tx,0,reserved[i],VN_HDR+14,0,0);post(tx,0);unchanged(VN_INVALID);cases++;}
    const uint64_t reserved_tx[]={tx.desc,tx.avail,tx.used};
    for(unsigned i=0;i<3;i++){setup();desc(rx,0,reserved_tx[i],VN_HDR+14,VQ_WRITE,0);post(rx,0);
        memcpy(snapshot,ram,sizeof ram);assert(vn_rx(&dev,7,frame,14)==VN_INVALID&&!memcmp(snapshot,ram,sizeof ram));cases++;}
    setup();assert(!vn_init(&dev,&mem,rx,rx,8)&&dev.generation==7);
    assert(vn_tx(&dev,8,sink,&dev)==VN_INVALID&&vn_rx(&dev,8,frame,14)==VN_INVALID);cases++;
    setup();desc(tx,0,DATA,VN_HDR+13,0,0);post(tx,0);unchanged(VN_INVALID);cases++;
    setup();desc(tx,0,DATA,VN_MAX_PACKET+1,0,0);post(tx,0);unchanged(VN_INVALID);cases++;
    assert(vn_rx(&dev,7,frame,13)==VN_INVALID&&vn_rx(&dev,7,frame,VN_MAX_FRAME+1)==VN_INVALID);cases++;
    printf("VirtIO-net frame queue: %u cases PASS\n",cases);
}
