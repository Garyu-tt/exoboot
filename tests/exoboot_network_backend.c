/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/network_backend.h"
#include "../bdk/net/meapi_msgbuf_replay.h"
static const uint8_t mac[6]={2,1,2,3,4,5},server[6]={2,1,2,3,4,6};
static unsigned frames,accept=1;
#define BASE 0x1000u
#define DATA (BASE+4096)
static uint8_t ram[8192],snapshot[8192],frame[14];
static struct exo_gmem_region region={BASE,sizeof ram,ram,3};
static struct exo_gmem mem={&region,1};
static const struct vn_layout rx={8,BASE,BASE+128,BASE+160},tx={8,BASE+256,BASE+384,BASE+416};
static const uint8_t guest[6]={2,1,2,3,4,7};
static uint8_t *at(uint64_t a){return ram+(size_t)(a-BASE);}
static void queues(struct vnc_device *v)
{
    memset(ram,0,sizeof ram);
    assert(vnc_status(v,1)&&vnc_status(v,3)&&vnc_features(v,VNC_FEATURES)&&
        vnc_status(v,11)&&vnc_configure(v,&mem,rx,tx)&&vnc_status(v,15));
    memset(frame,255,6);memcpy(frame+6,guest,6);frame[12]=8;
    uint8_t *p=at(tx.desc);vq_put32(p,DATA);vq_put32(p+8,26);
    memcpy(at(DATA)+12,frame,14);vq_put16(at(tx.avail)+2,1);
    p=at(rx.desc);vq_put32(p,DATA+64);vq_put32(p+8,26);vq_put16(p+12,VQ_WRITE);
    vq_put16(at(rx.avail)+2,1);
}

static int send(void *ctx,enum nt_endpoint ep,uint64_t ticket,uint32_t gen,const uint8_t *f,size_t n)
{
    struct nb_backend *b=ctx;
    assert(b->net.busy&&ticket==b->net.fabric.uplink.generation);
    if(ep==NT_GUEST){
        assert(gen==b->net.fabric.guest.generation&&n==14&&!memcmp(f,frame,n));
        frames++;return accept;
    }
    assert(ep==NT_MANAGEMENT&&!gen&&(n==DE_PACKET||n==AP_FRAME));
    assert(!nb_poll(b,b->epoch,b->last_seen));
    assert(de_broadcast(f));frames++;return accept;
}
struct scope_fixture {uint64_t ticket;int ready;};
static int scope_check(void *ctx,uint64_t ticket)
{
    struct scope_fixture *s=ctx;return s->ticket==ticket&&s->ready==1;
}
static void le32(uint8_t *p,uint32_t v)
{for(unsigned i=0;i<4;i++)p[i]=v>>(i*8);}
static size_t event_frame(uint8_t *out,uint32_t type,uint32_t status,unsigned flags,
    const uint8_t *payload,size_t n)
{
    memset(out,0,FE_HEADER+n);out[12]=0x88;out[13]=0x6c;
    out[14]=0x80;out[15]=1;out[20]=0x10;out[21]=0x18;out[23]=1;
    out[25]=2;de_put16(out+26,flags);dc_put32(out+28,type);dc_put32(out+32,status);
    dc_put32(out+44,n);out[48]=2;out[53]=1;
    if(n)memcpy(out+FE_HEADER,payload,n);
    return FE_HEADER+n;
}
struct replay_context {
    struct nb_backend *backend;
    uint64_t ticket;
    uint32_t now,event;
    int result;
};
static void completion(void *ctx,const struct mr_completion *c,const uint8_t *data,size_t n)
{
    struct replay_context *r=ctx;
    struct nb_backend *b=r->backend;
    if(c->kind==MR_EVENT){
        if(b->scan.active)
            r->result=nb_scan_wire(b,b->epoch,b->scan.sequence,b->scan.sync_id,0,0,data,n,r->now);
        else
            r->result=nb_link_wire(b,b->epoch,r->event,r->ticket,0,0,data,n,r->now);
    }else if(c->kind==MR_RECEIVED)
        r->result=nb_ingress(b,b->epoch,r->ticket,data,n,r->now);
    else assert(0);
}
static int captured(struct mr_replay *r,struct nb_backend *b,uint32_t id,
    enum mr_kind kind,uint64_t ticket,uint32_t event,uint32_t now,
    const uint8_t *bytes,size_t n)
{
    uint8_t item[32]={0},buffer[2048]={0};
    assert(n<=sizeof buffer-8);
    memcpy(buffer+8,bytes,n);
    enum mr_ring ring=kind==MR_EVENT?MR_CONTROL:MR_RX;
    item[0]=kind==MR_EVENT?0x0e:0x12;
    le32(item+4,id);unsigned off=kind==MR_EVENT?12:14;
    item[off]=n;item[off+1]=n>>8;
    assert(mr_expect(r,r->generation,kind,id,buffer,sizeof buffer));
    struct replay_context ctx={b,ticket,now,event,-1};
    assert(mr_consume(r,r->generation,ring,item,mr_stride(ring),8,completion,&ctx)==MR_OK);
    return ctx.result;
}
static void record(uint8_t *raw)
{
    const uint8_t rsn[]={48,18,1,0,0,15,172,4,1,0,0,15,172,4,1,0,0,15,172,2};
    memset(raw,0,148);le32(raw,109);le32(raw+4,148);
    raw[8]=2;raw[13]=1;raw[16]=16;raw[18]=1;raw[19]='x';
    raw[78]=196;raw[79]=255;raw[116]=128;le32(raw+120,sizeof rsn);
    memcpy(raw+128,rsn,sizeof rsn);
}
static void reply(uint8_t *out,unsigned type)
{
    uint8_t p[DC_PACKET]={0};
    p[0]=2;p[1]=1;p[2]=6;dc_put32(p+4,123);dc_put32(p+16,0xc0a80122);
    memcpy(p+28,mac,6);dc_put32(p+236,0x63825363);
    const uint8_t opts[]={53,1,0,54,4,192,168,1,1,1,4,255,255,255,0,
        3,4,192,168,1,1,51,4,0,0,0,60,255};
    memcpy(p+240,opts,sizeof opts);p[242]=type;
    de_wrap(out,server,mac,0xc0a80101,UINT32_MAX,67,68,p);
}
int main(void)
{
    unsigned cases=0;
    for(unsigned mode=0;mode<10;mode++){
        struct nb_backend b={0};
        struct mr_replay replay={0};assert(mr_begin(&replay,1));
        uint8_t raw[148],wire[DE_PACKET];record(raw);
        struct fm_record r={raw,sizeof raw,2412};
        struct wp_list p={.count=1,.item={{.id={1},.ref={2},.ssid={'x'},.len=1,.security=WP_WPA2}}};
        uint64_t t=0;
        assert(nb_attach(&b,7,0,send,&b));
        assert(!nb_scan(&b,6,1,&r,1,0));
        uint8_t event[FM_ESCAN_HEADER+sizeof raw];
        memset(event,0,sizeof event);le32(event,sizeof event);le32(event+4,109);
        event[8]=5;event[10]=1;
        raw[72]=1;raw[73]=0x10;raw[88]=1;
        memcpy(event+FM_ESCAN_HEADER,raw,sizeof raw);
        assert(nb_scan_begin(&b,7,1,5,109,0));
        assert(!nb_scan(&b,7,1,&r,1,0));
        uint8_t evt[FE_HEADER+sizeof event+2];
        size_t en=event_frame(evt,69,8,0,event,sizeof event);
        assert(nb_scan_wire(&b,7,1,5,1,0,evt,en,0)==FM_ESCAN_IGNORED);
        assert(nb_scan_wire(&b,7,1,6,0,0,evt,en,0)==FM_ESCAN_IGNORED);
        assert(captured(&replay,&b,1,MR_EVENT,0,0,0,evt,en)==FM_ESCAN_PENDING);
        assert(!b.cache.count&&!nb_select(&b,7,1,&p,p.item[0].id,0,127,0,&t));
        en=event_frame(evt,69,0,0,NULL,0);
        assert(captured(&replay,&b,2,MR_EVENT,0,0,0,evt,en)==FM_ESCAN_PUBLISHED);
        assert(b.cache.ap[0].security==NW_WPA2);
        assert(!nb_scan(&b,7,1,&r,1,0));
        assert(!nb_select(&b,7,2,&p,p.item[0].id,0,127,0,&t));
        assert(nb_select(&b,7,1,&p,p.item[0].id,0,127,0,&t));
        struct ns_target actual=b.net.fabric.uplink.target;
        assert(!nb_associated(&b,7,1,t+1,&actual,127,123,mac,1));
        en=event_frame(evt,16,0,1,NULL,0);
        assert(!nb_link_wire(&b,7,1,t,0,0,evt,en,1));
        assert(b.net.fabric.uplink.phase==NS_ASSOCIATING&&!b.net.fabric.dhcp.sent);

        if(mode==0){
            actual.security=NW_OPEN;
            assert(!nb_associated(&b,7,1,t,&actual,127,123,mac,1));
            assert(b.net.fabric.uplink.phase==NS_DRAINING);cases++;continue;
        }
        if(mode==1){
            assert(!nb_associated(&b,7,1,t,&actual,127,0,mac,1));
            assert(b.net.fabric.uplink.phase==NS_DRAINING);cases++;continue;
        }
        assert(nb_associated(&b,7,1,t,&actual,127,123,mac,1));
        assert(!nb_health(&b,7,1,1,1));
        assert(nb_poll(&b,7,1));reply(wire,2);
        assert(!nb_ingress(&b,6,t,wire,sizeof wire,2));
        assert(captured(&replay,&b,3,MR_RECEIVED,t,0,2,wire,sizeof wire)&&nb_poll(&b,7,2));
        reply(wire,5);assert(captured(&replay,&b,4,MR_RECEIVED,t,0,3,wire,sizeof wire));
        assert(!nb_commit(&b,7,t,127,1,3));
        for(unsigned i=0;i<3;i++){
            uint32_t now=3+i*1000;
            assert(nb_health(&b,7,2+i,1,now));
            assert(nb_poll(&b,7,now));
        }
        assert(!nb_commit(&b,7,t,127,0,3003));
        assert(nb_commit(&b,7,t,127,1,3003));
        assert(b.net.fabric.uplink.phase==NS_ONLINE);
        assert(!nb_guest_prepare(&b,7,NF_LINUX,mac,1,3003));
        assert(nb_guest_prepare(&b,7,NF_LINUX,guest,1,3003));
        queues(&b.net.fabric.guest);uint32_t gen=b.net.fabric.guest.generation;
        assert(!nb_guest_bind(&b,7,t,gen,0,3003));
        assert(nb_guest_bind(&b,7,t,gen,1,3003));
        accept=0;memcpy(snapshot,ram,sizeof ram);
        assert(nb_guest_tx(&b,7,gen,3003)==VN_BUSY&&!memcmp(snapshot,ram,sizeof ram));
        accept=1;
        assert(nb_guest_tx(&b,7,gen,3003)==VN_OK);
        assert(nb_guest_rx(&b,7,t,gen,frame,14,3003)==VN_OK);
        assert(!memcmp(at(DATA+64)+12,frame,14));

        if(mode==2){assert(!nb_health(&b,7,5,0,3004)&&b.fault&&!b.net.fabric.guest.link);cases++;continue;}
        if(mode==3){assert(!nb_poll(&b,7,4003)&&b.fault&&!b.net.fabric.guest.link);cases++;continue;}
        assert(!nb_lost(&b,6,5,t,3004));
        assert(!nb_lost(&b,7,5,t+1,3004));
        en=event_frame(evt,16,0,0,NULL,0);
        assert(!nb_link_wire(&b,7,5,t+1,0,0,evt,en,3004));
        evt[53]=2;assert(!nb_link_wire(&b,7,5,t,0,0,evt,en,3004));evt[53]=1;
        assert(captured(&replay,&b,5,MR_EVENT,t,5,3004,evt,en)&&b.net.fabric.uplink.phase==NS_DRAINING);
        assert(!b.net.fabric.guest.link);
        if(mode==5){
            assert(!nb_poll(&b,7,5004)&&b.fault);cases++;continue;
        }
        if(mode==6){
            assert(!nb_retire(&b,7,5,t,1,3005));
            assert(b.net.fabric.uplink.phase==NS_DRAINING);
        }

        if(mode==4){assert(!nb_retire(&b,7,6,t,0,3005)&&b.fault&&!b.net.fabric.guest.link);cases++;continue;}
        assert(!nb_detach(&b,7,1,3005));
        assert(nb_retire(&b,7,6,t,1,3005));
        assert(!nb_detach(&b,7,0,3005)&&nb_detach(&b,7,1,3005));
        assert(!nb_attach(&b,7,3006,send,&b)&&nb_attach(&b,8,3006,send,&b));
        assert(!b.cache.count&&!nb_health(&b,7,99,1,3006));
        assert(!nb_guest_bind(&b,8,t,gen,1,3006));
        if(mode==7){
            raw[0]=0;assert(!nb_scan(&b,8,1,&r,1,3006)&&!b.cache.count);cases++;continue;
        }
        assert(nb_scan(&b,8,1,&r,1,3006));
        uint64_t next;assert(nb_select(&b,8,1,&p,p.item[0].id,0,127,3006,&next)&&next>t);
        if(mode==8){
            assert(!nb_associated(&b,8,1,next,&actual,127,124,guest,3007));
            assert(b.net.fabric.uplink.phase==NS_DRAINING);
        }else if(mode==9){
            assert(nb_associated(&b,8,1,next,&actual,127,124,mac,3007));
            assert(!nb_ingress(&b,8,t,wire,sizeof wire,3007));
            assert(!nb_guest_bind(&b,8,next,gen,1,3007));
        }

        cases++;
    }
    struct nb_backend b={0};
    uint8_t raw[148];record(raw);
    struct fm_record r={raw,sizeof raw,2412};
    assert(nb_attach(&b,7,0,send,&b));
    assert(nb_scan_begin(&b,7,2,5,109,0));
    assert(nb_scan_event(&b,7,2,5,FM_ESCAN_ABORT,NULL,0,1)==FM_ESCAN_FAILED);
    assert(!nb_scan(&b,7,2,&r,1,1)&&nb_scan(&b,7,3,&r,1,1));cases++;
    assert(nb_scan_begin(&b,7,4,5,109,1));
    for(unsigned i=1;i<=30;i++)assert(nb_health(&b,7,i,1,i*1000));
    assert(nb_health(&b,7,31,1,30001)&&!b.scan.active);
    assert(!nb_scan(&b,7,4,&r,1,30001)&&nb_scan(&b,7,5,&r,1,30001));cases++;
    uint8_t evt[FE_HEADER+FM_ESCAN_HEADER+2],payload[FM_ESCAN_HEADER]={0};
    le32(payload,sizeof payload);le32(payload+4,109);payload[8]=5;
    size_t en=event_frame(evt,69,0,0,payload,sizeof payload);
    struct fe_event e={0};assert(fe_decode(evt,en,&e));struct fe_event old=e;
    for(size_t n=0;n<en;n++){
        assert(!fe_decode(evt,n,&e)&&!memcmp(&old,&e,sizeof e));cases++;
    }
    const unsigned bad[]={12,13,14,15,18,19,20,21,22,23,24,25,44};
    for(unsigned i=0;i<sizeof bad/sizeof bad[0];i++){
        evt[bad[i]]^=1;assert(!fe_decode(evt,en,&e));evt[bad[i]]^=1;cases++;
    }
    enum fm_escan_event k;const uint8_t *data;size_t size;
    assert(fe_scan(&e,109,5,&k,&data,&size)&&k==FM_ESCAN_SUCCESS&&!data&&!size);
    assert(!fe_scan(&e,109,6,&k,&data,&size));cases++;
    evt[en]=evt[en+1]=0;assert(fe_decode(evt,en+2,&e));
    evt[en+1]=1;assert(!fe_decode(evt,en+2,&e));cases++;
    for(unsigned phase=0;phase<3;phase++){
        struct nb_backend guarded={0};struct scope_fixture scope={42,1};
        uint8_t raw[148],wire[DE_PACKET];record(raw);
        struct fm_record row={raw,sizeof raw,2412};
        struct wp_list profiles={.count=1,.item={{.id={1},.ref={2},.ssid={'x'},.len=1,.security=WP_WPA2}}};
        uint64_t t;
        assert(nb_attach(&guarded,7,0,send,&guarded)&&nb_scan(&guarded,7,1,&row,1,0));
        assert(nb_select(&guarded,7,1,&profiles,profiles.item[0].id,0,127,0,&t));
        assert(!nb_bind_scope(&guarded,7,t+1,42,scope_check,&scope,0));
        assert(!nb_bind_scope(&guarded,7,t,41,scope_check,&scope,0));
        assert(nb_bind_scope(&guarded,7,t,42,scope_check,&scope,0));
        assert(!nb_bind_scope(&guarded,7,t,42,scope_check,&scope,0));
        if(phase){
            struct ns_target target=guarded.net.fabric.uplink.target;
            assert(nb_associated(&guarded,7,1,t,&target,127,123,mac,1));
        }
        if(phase==2){
            assert(nb_poll(&guarded,7,1));reply(wire,2);
            assert(nb_ingress(&guarded,7,t,wire,sizeof wire,2)&&nb_poll(&guarded,7,2));
            reply(wire,5);assert(nb_ingress(&guarded,7,t,wire,sizeof wire,3));
            for(unsigned j=0;j<3;j++){
                assert(nb_health(&guarded,7,2+j,1,3+j*1000));
                assert(nb_poll(&guarded,7,3+j*1000));
            }
            assert(nb_commit(&guarded,7,t,127,1,3003));
            assert(nb_guest_prepare(&guarded,7,NF_LINUX,guest,1,3003));
            assert(nb_guest_bind(&guarded,7,t,guarded.net.fabric.guest.generation,1,3003));
            assert(guarded.net.fabric.guest.link);
        }
        unsigned before=frames;
        scope.ready=0;
        assert(!nb_poll(&guarded,7,phase==2?3004:1));
        assert(guarded.fault&&!guarded.attached&&!guarded.scope_check&&
            guarded.net.fabric.uplink.phase==NS_FAULT&&!guarded.net.fabric.guest.link&&
            !guarded.net.fabric.uplink.lease.address&&frames==before);
        scope.ready=1;assert(!nb_poll(&guarded,7,phase==2?3004:1));
        cases++;
    }
    printf("FullMAC normalized backend lifecycle: %u cases PASS (%u frames)\n",cases,frames);
}
