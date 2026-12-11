/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/remote/meapi_link.h"
#include "../exoboot/remote/meapi_pad.h"
#include "../nyx/nyx_gui/frontend/widgets/credential_isolation.h"

/* Synthetic supervisor; real link state machine, simulated transport stop.
 * No live USB operations or production callbacks. */
struct fixture {
    struct ci_session session;
    struct meapi_link link;
    struct meapi_pad pad;
    uint8_t rx[MEAPI_MUX_FRAME],tx[MEAPI_MUX_FRAME];
    uint8_t image[64],delta[64];
    unsigned pointer,release,local_origin,screenshot_blocked;
    unsigned dma_rx,dma_tx,stop_wait,stops,other_calls,public_frame;
    unsigned retired,consumer_calls;
};
static struct fixture f;
static int unexpected_enum(void *ctx){((struct fixture*)ctx)->other_calls++;return EXOP_FAIL;}
static int unexpected_rx(void *ctx,uint8_t *b,size_t n)
{(void)b;(void)n;return unexpected_enum(ctx);}
static int unexpected_tx(void *ctx,const uint8_t *b,size_t n)
{(void)b;(void)n;return unexpected_enum(ctx);}
static int unexpected_poll(void *ctx,size_t *n)
{(void)n;return unexpected_enum(ctx);}
static int stop(void *ctx)
{
    struct fixture *m=ctx;m->stops++;
    if(m->stop_wait){m->stop_wait--;return EXOP_WAIT;}
    m->dma_rx=m->dma_tx=0;return EXOP_OK;
}
static const struct exo_passive_io io={unexpected_enum,unexpected_rx,unexpected_poll,
    unexpected_tx,unexpected_poll,stop,NULL};
static void setup(unsigned in,unsigned out,unsigned wait)
{
    memset(&f,0,sizeof f);
    assert(meapi_link_start(&f.link,f.rx,f.tx));
    f.link.phase=ML_RUN;f.link.generation=f.link.previous=20;
    assert(meapi_mux_init(&f.link.mux,20));
    uint8_t packet[4];exo_cmd_put(packet,MS_CAPTURE);
    assert(meapi_mux_encode(f.rx,sizeof f.rx,20,0,1,packet,4)==28);
    assert(meapi_mux_ingest(&f.link.mux,f.rx,28)==MUX_OK);
    assert(ms_offer_encoded(&f.link.screen,f.image,sizeof f.image,20));
    memset(f.tx,0x5a,sizeof f.tx);memset(f.delta,0x6b,sizeof f.delta);
    f.link.in=(enum meapi_transfer)in;f.link.out=(enum meapi_transfer)out;
    f.dma_rx=in==ML_PENDING;f.dma_tx=out==ML_PENDING;
    f.pad.active=1;f.pointer=f.release=1;f.stop_wait=wait;f.local_origin=1;
    f.public_frame=1;
}
static unsigned allzero(const void *ptr,size_t n)
{
    const uint8_t *b=ptr;for(size_t i=0;i<n;i++)if(b[i])return 0;
    return 1;
}
static unsigned evidence(void)
{
    unsigned e=0;
    if(!f.pointer)e|=CI_POINTER_DRAINED;
    if(!f.pad.active)e|=CI_PAD_DRAINED;
    if(!f.release)e|=CI_LVGL_NEUTRAL;
    if(f.link.phase==ML_OFF&&!f.link.screen.pixels)e|=CI_CAPTURE_STOPPED;
    if(f.link.phase==ML_OFF&&!f.dma_rx&&!f.dma_tx&&f.retired&&
       allzero(f.rx,sizeof f.rx)&&allzero(f.tx,sizeof f.tx)&&
       allzero(&f.link.mux,sizeof f.link.mux)&&allzero(&f.link.packet,sizeof f.link.packet))
        e|=CI_TX_DRAINED;
    if(allzero(f.delta,sizeof f.delta))e|=CI_DELTA_CLEARED;
    if(f.screenshot_blocked)e|=CI_SCREENSHOT_BLOCKED;
    if(f.local_origin)e|=CI_LOCAL_ORIGIN;
    return e;
}
static void retire(void)
{
    assert(f.link.phase==ML_OFF&&!f.dma_rx&&!f.dma_tx);
    ce_zero(f.rx,sizeof f.rx);ce_zero(f.tx,sizeof f.tx);
    ce_zero(&f.link.mux,sizeof f.link.mux);ce_zero(&f.link.packet,sizeof f.link.packet);
    ce_zero(f.delta,sizeof f.delta);f.retired=1;
}
static int sink(void *ctx,enum ce_kind kind,const unsigned char *secret,unsigned n)
{
    struct fixture *m=ctx;
    assert(kind==CE_WLAN_PASSPHRASE&&n==8);
    for(unsigned i=0;i<n;i++)assert(secret[i]=='x');
    assert(!ci_public(&m->session)&&evidence()==CI_DRAIN_ALL);
    m->consumer_calls++;return 1;
}
static void drain(unsigned wait)
{
    assert(ci_begin(&f.session,1,1));meapi_link_cancel(&f.link);
    f.screenshot_blocked=1;f.pointer=0;mp_clear(&f.pad);
    for(unsigned i=0;i<wait;i++){
        meapi_link_step(&f.link,&io,&f);
        assert(f.link.phase==ML_STOP&&!f.retired);
        assert(f.tx[0]==0x5a&&f.delta[0]==0x6b);
        assert(!ci_enter(&f.session,1,CE_WLAN_PASSPHRASE,evidence(),1));
    }
    meapi_link_step(&f.link,&io,&f);assert(f.link.phase==ML_OFF);
    assert(!ci_enter(&f.session,1,CE_WLAN_PASSPHRASE,evidence(),1));
    retire();
    assert(!ci_enter(&f.session,1,CE_WLAN_PASSPHRASE,evidence(),1));
    f.release=0;
    assert(evidence()==CI_DRAIN_ALL);
    assert(ci_enter(&f.session,1,CE_WLAN_PASSPHRASE,evidence(),1));
    f.public_frame=0;
}
static unsigned restoration(void)
{
    unsigned e=evidence();
    if(f.public_frame)e|=CI_PUBLIC_FRAME;
    if(f.session.editor.phase==CE_IDLE&&
       allzero(f.session.editor.secret,CE_MAX)&&allzero(f.session.editor.confirmation,CE_MAX))
        e|=CI_SECRET_WIPED;
    return e;
}
int main(void)
{
    unsigned cases=0;
    for(unsigned in=ML_IDLE;in<=ML_READY;in++)
    for(unsigned out=ML_IDLE;out<=ML_READY;out++)
    for(unsigned wait=0;wait<8;wait++){
        setup(in,out,wait);drain(wait);
        for(unsigned pass=0;pass<2;pass++){
            for(unsigned i=0;i<8;i++)assert(ci_key(&f.session,1,evidence(),1,'x'));
            assert(ci_next(&f.session,1,evidence(),1));
        }
        assert(ci_submit(&f.session,1,evidence(),1,sink,&f)&&f.consumer_calls==1);
        assert(!ci_restore(&f.session,1,restoration()));
        f.public_frame=1;assert(ci_restore(&f.session,1,restoration()));
        assert(ci_public(&f.session)&&!f.other_calls&&f.stops==wait+1);
        assert(!ci_key(&f.session,1,evidence(),1,'x'));cases++;
    }
    for(unsigned fault=0;fault<8;fault++){
        setup(ML_PENDING,ML_PENDING,2);drain(2);
        assert(ci_key(&f.session,1,evidence(),1,'x'));
        switch(fault){
        case 0:f.pointer=1;break;
        case 1:f.pad.active=1;break;
        case 2:f.release=1;break;
        case 3:f.link.phase=ML_ENUM;break;
        case 4:f.tx[0]=1;break;
        case 5:f.delta[0]=1;break;
        case 6:f.screenshot_blocked=0;break;
        case 7:f.local_origin=0;break;
        }
        assert(!ci_check(&f.session,1,evidence(),1));
        assert(f.session.phase==CI_RESTORE&&!ci_public(&f.session));
        assert(allzero(f.session.editor.secret,CE_MAX)&&!f.consumer_calls);
        f.public_frame=1;assert(!ci_restore(&f.session,1,restoration()));cases++;
    }
    printf("Credential transport harness: %u cases PASS\n",cases);
}
