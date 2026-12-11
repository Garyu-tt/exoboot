/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/wlan_nonce.h"
struct mock { uint8_t id[WN_ID]; uint64_t high; unsigned fail,calls; };
static int read_high(void *ctx,const uint8_t id[WN_ID],uint64_t *v)
{
    struct mock *m=ctx;
    if(memcmp(id,m->id,WN_ID)||m->fail==3)return 0;
    *v=m->high;return 1;
}
static int reserve(void *ctx,const uint8_t id[WN_ID],uint64_t old,uint64_t end)
{
    struct mock *m=ctx;m->calls++;
    if(memcmp(id,m->id,WN_ID)||old!=m->high||end<=old||m->fail==1)return 0;
    m->high=end;
    return m->fail!=2; /* durable commit, acknowledgement lost */
}
static const struct wn_ops ops={read_high,reserve};
static uint64_t value(const uint8_t b[WN_BYTES])
{
    assert(!memcmp(b,"WCR1",4));
    uint64_t x=0;for(unsigned i=4;i<12;i++)x=(x<<8)|b[i];
    return x;
}
static void bind(struct wn_lease *s,struct mock *m)
{assert(wn_bind(s,&ops,m,m->id));}
int main(void)
{
    unsigned cases=0;
    uint8_t b[WN_BYTES],sentinel[WN_BYTES];memset(sentinel,0xa5,sizeof sentinel);
    /* Crash after any number of issued nonces in two consecutive leases.
     * Persisted high water survives; every allocated value is unique. */
    for(unsigned a=0;a<=2*WN_BATCH;a++)for(unsigned c=0;c<=2*WN_BATCH;c++){
        struct mock m={.id={1}};
        struct wn_lease s={0};bind(&s,&m);
        uint64_t prev=0;int seen=0;
        for(unsigned boot=0;boot<3;boot++){
            unsigned count=boot==0?a:boot==1?c:1;
            for(unsigned i=0;i<count;i++){
                assert(wn_next(&s,b));uint64_t x=value(b);
                assert(!seen||x>prev);prev=x;seen=1;
                assert(x<m.high);
            }
            s=(struct wn_lease){0};bind(&s,&m);
        }
        cases++;
    }
    for(unsigned fail=1;fail<=2;fail++){
        struct mock m={.id={1}};struct wn_lease s={0};bind(&s,&m);
        m.fail=fail;memcpy(b,sentinel,sizeof b);
        assert(!wn_next(&s,b)&&s.state==WN_FAULT&&!memcmp(b,sentinel,sizeof b));
        assert(!wn_next(&s,b)&&m.calls==1);
        assert(m.high==(fail==2?WN_BATCH:0));
        s=(struct wn_lease){0};m.fail=0;bind(&s,&m);
        assert(wn_next(&s,b)&&value(b)==(fail==2?WN_BATCH:0));cases++;
    }
    for(unsigned offset=0;offset<=2*WN_BATCH;offset++){
        struct mock m={.id={1},.high=UINT64_MAX-offset};
        struct wn_lease s={0};memcpy(b,sentinel,sizeof b);
        int ok=wn_bind(&s,&ops,&m,m.id);
        assert(ok==(offset!=0));
        assert(wn_next(&s,b)==(offset>=WN_BATCH));
        if(offset<WN_BATCH)assert(!memcmp(b,sentinel,sizeof b)&&s.state==WN_FAULT);
        else assert(value(b)==UINT64_MAX-offset);
        cases++;
    }
    /* Stale reserve rejected by backend; no concurrent allocation. */
    struct mock m={.id={1}};struct wn_lease s={0},t={0};
    bind(&s,&m);bind(&t,&m);assert(wn_next(&s,b));
    assert(!wn_next(&t,b)&&t.state==WN_FAULT);
    assert(!wn_bind(&s,&ops,&m,m.id));cases++;
    uint8_t wrong[WN_ID]={2},zero[WN_ID]={0};t=(struct wn_lease){0};
    assert(!wn_bind(&t,&ops,&m,zero)&&t.state==WN_EMPTY);
    assert(!wn_bind(&t,&ops,&m,wrong)&&t.state==WN_FAULT);cases++;
    t=(struct wn_lease){0};m.fail=3;
    assert(!wn_bind(&t,&ops,&m,m.id)&&!wn_next(&t,b));cases++;
    printf("WLAN nonce lifecycle: %u cases PASS\n",cases);
}
