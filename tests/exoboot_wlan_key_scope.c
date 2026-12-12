/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/wlan_key_scope.h"
struct fixture {
    struct wk_binding b;
    uint64_t high;
    unsigned calls,reserves,changes,fail;
};
static int current(void *ctx,struct wk_binding *out)
{
    struct fixture *f=ctx;
    if(f->fail==1)return 0;
    *out=f->b;return 1;
}
static int read_high(void *ctx,const uint8_t *key,uint64_t *out)
{
    struct fixture *f=ctx;if(memcmp(key,f->b.key,16))return 0;
    *out=f->high;return 1;
}
static int reserve(void *ctx,const uint8_t *key,uint64_t old,uint64_t end)
{
    struct fixture *f=ctx;
    if(memcmp(key,f->b.key,16)||old!=f->high||f->fail==2)return 0;
    f->high=end;f->reserves++;if(f->changes==1)f->b.epoch++;return 1;
}
/* Noncryptographic fixture checks only lifecycle, never a real provider. */
static int seal(void *ctx,const struct wk_binding *b,const uint8_t *iv,
    const uint8_t *aad,const uint8_t *in,uint8_t *out,uint8_t *tag)
{
    struct fixture *f=ctx;
    assert(wk_same(b,&f->b)&&!memcmp(iv,"WCR1",4)&&aad);
    f->calls++;memcpy(out,in,64);memset(tag,7,16);
    if(f->changes==2)f->b.epoch++;
    return f->fail!=3;
}
static int open_record(void *ctx,const struct wk_binding *b,const uint8_t *iv,
    const uint8_t *aad,const uint8_t *in,const uint8_t *tag,uint8_t *out)
{
    struct fixture *f=ctx;
    assert(wk_same(b,&f->b)&&iv&&aad&&tag);
    f->calls++;memcpy(out,in,64);
    if(f->changes==3)f->b.epoch++;
    return f->fail==4?-1:f->fail==5?0:1;
}
static const struct wk_ops ops={current,seal,open_record};
static const struct wn_ops ns={read_high,reserve};
static void setup(struct fixture *f,struct wk_scope *s)
{
    *f=(struct fixture){.b={.device={1},.key={2},.epoch=1}};
    *s=(struct wk_scope){0};
    assert(wk_bind(s,&ops,&ns,f,f->b.device));
}
int main(void)
{
    struct fixture f;struct wk_scope s;
    uint8_t iv[12],aad[72]={0},in[64]={0},out[64],tag[16]={0},old[64];
    memset(old,0xa5,64);unsigned cases=0;
    for(unsigned mode=0;mode<4;mode++){
        setup(&f,&s);
        if(mode==0)f.b.device[0]++;
        if(mode==1)f.b.key[0]++;
        if(mode==2)f.b.epoch++;
        if(mode==3)f.fail=1;
        assert(!wk_nonce(&s,iv)&&s.state==WK_REVOKED&&!f.reserves&&!f.calls);
        cases++;
    }
    for(unsigned mode=0;mode<6;mode++){
        setup(&f,&s);memcpy(out,old,64);
        assert(wk_nonce(&s,iv));
        assert(!wk_nonce(&s,iv)); /* only one outstanding reservation */
        if(mode==0)iv[11]^=1;
        if(mode==1)f.b.epoch++;
        if(mode==2)f.fail=3;
        if(mode==3)f.changes=2;
        if(mode==4)f.b.key[0]++;
        assert(wk_seal(&s,iv,aad,in,out,tag)==(mode==5));
        if(mode!=5)assert(!memcmp(out,old,64));
        assert(!wk_seal(&s,iv,aad,in,out,tag));cases++;
    }
    for(unsigned mode=0;mode<5;mode++){
        setup(&f,&s);memcpy(out,old,64);
        assert(wk_nonce(&s,iv)&&wk_seal(&s,iv,aad,in,out,tag));
        memcpy(out,old,64);
        if(mode==0)f.fail=4;
        if(mode==1)f.fail=5;
        if(mode==2)f.changes=3;
        if(mode==3)f.b.device[0]++;
        assert(wk_open(&s,iv,aad,in,tag,out)==(mode==4));
        if(mode!=4)assert(!memcmp(out,old,64));
        assert(s.state==(mode==0||mode==2||mode==3?WK_REVOKED:WK_ACTIVE));cases++;
    }
    for(unsigned mode=0;mode<2;mode++){
        setup(&f,&s);f.fail=mode==0?2:0;f.changes=mode==1?1:0;
        assert(!wk_nonce(&s,iv)&&s.state==WK_REVOKED);
        assert(!wk_bind(&s,&ops,&ns,&f,f.b.device));cases++;
    }
    setup(&f,&s);
    for(unsigned i=0;i<2*WN_BATCH+1;i++){
        assert(wk_nonce(&s,iv)&&wk_seal(&s,iv,aad,in,out,tag));
        assert(!wk_seal(&s,iv,aad,in,out,tag));cases++;
    }
    assert(f.reserves==3);
    wk_revoke(&s);assert(!wk_nonce(&s,iv)&&!wk_open(&s,iv,aad,in,tag,out));cases++;
    printf("WLAN key scope: %u cases PASS\n",cases);
}
