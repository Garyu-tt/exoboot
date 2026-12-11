/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/virtio_net_config.h"
#define BASE 0x1000u
#define DATA (BASE+4096)
static unsigned char ram[8192],snapshot[8192],frame[14],received[14];
static struct exo_gmem_region region={BASE,sizeof ram,ram,3};
static struct exo_gmem mem={&region,1};
static const struct vn_layout rx={8,BASE,BASE+128,BASE+160};
static const struct vn_layout tx={8,BASE+256,BASE+384,BASE+416};
static const uint8_t mac[]={2,1,2,3,4,5};
static struct vnc_device d;
static unsigned char *at(uint64_t a){return ram+(size_t)(a-BASE);}
static void setup(void){memset(ram,0,sizeof ram);assert(vnc_init(&d,mac,7));}
static void negotiate(uint64_t f)
{
    assert(vnc_status(&d,1)&&vnc_status(&d,3)&&vnc_features(&d,f)&&vnc_status(&d,11));
}
static void configure(void){assert(vnc_configure(&d,&mem,rx,tx));assert(vnc_status(&d,15));}
static void post(struct vn_layout l,unsigned flags)
{
    unsigned char *p=at(l.desc);vq_put32(p,DATA);vq_put32(p+8,26);vq_put16(p+12,(uint16_t)flags);
    vq_put16(at(l.avail)+2,1);
}
static int sink(void *ctx,const unsigned char *b,size_t n)
{assert(ctx==&d&&n==14);memcpy(received,b,n);return 1;}
int main(void)
{
    unsigned cases=0;
    for(unsigned stage=0;stage<5;stage++){
        for(unsigned status=1;status<=255;status++){
            setup();
            if(stage>=1)assert(vnc_status(&d,1));
            if(stage>=2){assert(vnc_status(&d,3));assert(vnc_features(&d,VNC_FEATURES));}
            if(stage>=3)assert(vnc_status(&d,11));
            if(stage>=4)configure();
            unsigned old=d.status;
            unsigned expected=(status==old||status==(old|128)||
                (stage==0&&status==1)||(stage==1&&status==3)||(stage==2&&status==11));
            assert(vnc_status(&d,status)==(int)expected);
            assert(d.status==(expected?status:old));cases++;
        }
    }
    for(unsigned i=0;i<64;i++){
        setup();assert(vnc_status(&d,1)&&vnc_status(&d,3));
        uint64_t bit=UINT64_C(1)<<i;
        assert(vnc_features(&d,VNC_F_VERSION_1|bit));
        assert(vnc_status(&d,11)==!!(bit&VNC_FEATURES));
        assert(d.status==((bit&VNC_FEATURES)?11:3));cases++;
    }
    for(unsigned opt=0;opt<4;opt++){
        setup();negotiate(VNC_F_VERSION_1|(opt&1?VNC_F_MAC:0)|(opt&2?VNC_F_STATUS:0));
        configure();assert(vnc_ready(&d,7));cases++;
    }
    setup();assert(vnc_status(&d,1)&&vnc_status(&d,3)&&vnc_features(&d,VNC_F_MAC));
    assert(!vnc_status(&d,11)&&d.status==3);assert(vnc_status(&d,0)&&d.generation==8);cases++;
    setup();negotiate(VNC_FEATURES);
    assert(!vnc_status(&d,15)&&!vnc_configure(&d,&mem,rx,rx)&&!d.queues);
    configure();assert(!vnc_configure(&d,&mem,rx,tx)&&!vnc_features(&d,0));cases++;
    unsigned char cfg[8];assert(vnc_config_read(&d,0,cfg,8)&&!memcmp(cfg,mac,6)&&!cfg[6]&&!cfg[7]);
    assert(vnc_link(&d,1)&&d.config_generation==1&&vnc_link(&d,1)&&d.config_generation==1);
    assert(vnc_config_read(&d,6,cfg,2)&&cfg[0]==1&&!cfg[1]);
    assert(!vnc_config_read(&d,7,cfg,2)&&!vnc_link(&d,2));cases++;
    post(tx,0);memcpy(at(DATA)+12,"abcdefghijklm",14);
    assert(vnc_tx(&d,7,sink,&d)==VN_OK&&!memcmp(received,at(DATA)+12,14));
    post(rx,VQ_WRITE);assert(vnc_rx(&d,7,received,14)==VN_OK);
    assert(!memcmp(at(DATA)+12,received,14)&&vq_le32(at(rx.used)+8)==26);cases++;
    setup();negotiate(VNC_FEATURES);configure();post(tx,0);
    memcpy(snapshot,ram,sizeof ram);
    assert(vnc_tx(&d,7,sink,&d)==VN_BUSY&&!memcmp(snapshot,ram,sizeof ram));
    assert(vnc_link(&d,1)&&vnc_tx(&d,6,sink,&d)==VN_INVALID&&d.status==15);
    at(DATA)[0]=1;
    assert(vnc_tx(&d,7,sink,&d)==VN_INVALID&&d.status==(15|64));
    assert(vnc_tx(&d,7,sink,&d)==VN_INVALID&&!vnc_status(&d,15));cases++;
    assert(vnc_status(&d,0)&&d.generation==8&&d.status==0&&!d.queues&&!d.accepted&&d.link);
    assert(!memcmp(d.mac,mac,6)&&!vnc_ready(&d,7));
    assert(vnc_rx(&d,7,frame,14)==VN_INVALID);cases++;
    setup();assert(vnc_status(&d,128)&&!vnc_status(&d,1)&&vnc_status(&d,0));
    d.generation=UINT32_MAX;assert(!vnc_status(&d,0));cases++;
    setup();negotiate(VNC_FEATURES);
    assert(vnc_configure(&d,&mem,rx,tx)&&vnc_link(&d,1));
    post(rx,VQ_WRITE);post(tx,0);memcpy(snapshot,ram,sizeof ram);
    assert(vnc_tx(&d,7,sink,&d)==VN_INVALID&&vnc_rx(&d,7,frame,14)==VN_INVALID);
    assert(!memcmp(snapshot,ram,sizeof ram)&&vnc_status(&d,15));
    assert(vnc_tx(&d,7,NULL,NULL)==VN_INVALID&&d.status==15);
    assert(vnc_rx(&d,7,NULL,14)==VN_INVALID&&d.status==15);
    assert(vnc_status(&d,128|15)&&vnc_tx(&d,7,sink,&d)==VN_INVALID);
    assert(!memcmp(snapshot,ram,sizeof ram));cases++;
    setup();negotiate(VNC_FEATURES);configure();assert(vnc_link(&d,1));
    post(rx,0);memcpy(snapshot,ram,sizeof ram);
    assert(vnc_rx(&d,7,frame,14)==VN_INVALID&&d.status==(15|64));
    assert(!memcmp(snapshot,ram,sizeof ram));cases++;
    setup();for(unsigned i=0;i<256;i++)assert(vnc_link(&d,(i+1)&1));
    assert(!d.config_generation&&!d.link);cases++;
    uint8_t bad[6]={0};assert(!vnc_init(&d,bad,1));bad[0]=1;assert(!vnc_init(&d,bad,1));cases++;
    printf("VirtIO-net config: %u cases PASS\n",cases);
}
