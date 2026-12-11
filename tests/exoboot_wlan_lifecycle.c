/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/wlan_key_scope.h"
#include "../exoboot/core/wlan_mbedtls.h"
#include "../nyx/nyx_gui/frontend/widgets/credential_entry.h"

/* Offline integration fixture. Durable counter and key are simulated,
 * real AEAD is supplied by pinned Mbed TLS. All credentials synthetic. */
struct lab {
    struct wk_binding binding;
    uint64_t high;
    uint8_t key[32];
    unsigned fail,delivered,seal_calls,open_calls;
};
static int current(void *ctx,struct wk_binding *b)
{
    struct lab *l=ctx;*b=l->binding;return 1;
}
static int read_high(void *ctx,const uint8_t *id,uint64_t *out)
{
    struct lab *l=ctx;
    if(memcmp(id,l->binding.key,16))return 0;
    *out=l->high;return 1;
}
static int reserve(void *ctx,const uint8_t *id,uint64_t old,uint64_t end)
{
    struct lab *l=ctx;
    if(memcmp(id,l->binding.key,16)||old!=l->high||l->fail==1)return 0;
    l->high=end;return l->fail!=2;
}
static int seal(void *ctx,const struct wk_binding *b,const uint8_t *iv,
    const uint8_t *aad,const uint8_t *in,uint8_t *out,uint8_t *tag)
{
    struct lab *l=ctx;l->seal_calls++;
    if(!wk_same(b,&l->binding)||l->fail==3)return 0;
    return wc_mbedtls_seal(l->key,iv,aad,in,out,tag);
}
static int open_record(void *ctx,const struct wk_binding *b,const uint8_t *iv,
    const uint8_t *aad,const uint8_t *in,const uint8_t *tag,uint8_t *out)
{
    struct lab *l=ctx;l->open_calls++;
    if(!wk_same(b,&l->binding)||l->fail==4)return -1;
    return wc_mbedtls_open(l->key,iv,aad,in,tag,out);
}
static const struct wk_ops ops={current,seal,open_record};
static const struct wn_ops ns={read_high,reserve};
static const struct wc_profile profile={
    .network={1},.credential={2},.ssid={'l','a','b'},.ssid_len=3,
    .security=WC_WPA2_PERSONAL
};
static const uint8_t secret[]="synthetic-wlan";
static void init(struct lab *l)
{
    *l=(struct lab){.binding={.device={1},.key={2},.epoch=1}};
    for(unsigned i=0;i<32;i++)l->key[i]=(uint8_t)(i+1);
}
static void boot(struct lab *l,struct wk_scope *s,struct wc_crypto *c)
{
    *s=(struct wk_scope){0};assert(wk_bind(s,&ops,&ns,l,l->binding.device));
    *c=(struct wc_crypto){s,wk_nonce,wk_seal,wk_open};
}
static int consume(void *ctx,const uint8_t *p,size_t n)
{
    struct lab *l=ctx;
    assert(n==sizeof secret-1&&!memcmp(p,secret,n));
    l->delivered++;return 1;
}
struct submission { struct wc_crypto *crypto;uint8_t *record; };
static int submit(void *ctx,enum ce_kind kind,const unsigned char *p,unsigned n)
{
    struct submission *s=ctx;
    return kind==CE_WLAN_PASSPHRASE&&wc_create(s->record,&profile,p,n,s->crypto);
}
static void enter(struct ce_entry *e)
{
    assert(ce_begin(e,1,CE_WLAN_PASSPHRASE,CE_ALL));
    for(unsigned pass=0;pass<2;pass++){
        for(unsigned i=0;i<sizeof secret-1;i++)
            assert(ce_append(e,1,CE_ALL,secret[i]));
        assert(ce_next(e,1,CE_ALL));
    }
}
static uint64_t counter(const uint8_t b[WC_SIZE])
{
    assert(!memcmp(b+WC_HEADER,"WCR1",4));
    uint64_t n=0;
    for(unsigned i=4;i<12;i++)n=(n<<8)|b[WC_HEADER+i];
    return n;
}
int main(void)
{
    struct lab l;struct wk_scope s;struct wc_crypto c;
    uint8_t rec[WC_SIZE],saved[WC_SIZE],prev[WC_SIZE];unsigned cases=0;
    init(&l);boot(&l,&s,&c);
    struct ce_entry e={0};enter(&e);
    struct submission sub={&c,rec};
    assert(ce_deliver(&e,1,CE_ALL,submit,&sub)&&e.phase==CE_IDLE);
    for(unsigned i=0;i<CE_MAX;i++)assert(!e.secret[i]&&!e.confirmation[i]);
    assert(wc_use(rec,sizeof rec,&profile,&c,consume,&l)&&l.delivered==1);
    memcpy(saved,rec,sizeof rec);cases++;
    /* Reboot at each boundary, including completely consumed lease. */
    for(unsigned n=0;n<=2*WN_BATCH;n++){
        init(&l);boot(&l,&s,&c);
        for(unsigned i=0;i<n;i++){
            assert(wc_create(rec,&profile,secret,sizeof secret-1,&c));
            assert(counter(rec)==i);
        }
        uint64_t high=l.high;wk_revoke(&s);boot(&l,&s,&c);
        assert(wc_create(rec,&profile,secret,sizeof secret-1,&c));
        assert(counter(rec)==high);
        assert(wc_use(rec,sizeof rec,&profile,&c,consume,&l));cases++;
    }
    for(unsigned mode=1;mode<=3;mode++){
        init(&l);boot(&l,&s,&c);l.fail=mode;
        memset(rec,0xa5,sizeof rec);memcpy(prev,rec,sizeof rec);
        assert(!wc_create(rec,&profile,secret,sizeof secret-1,&c));
        assert(!memcmp(rec,prev,sizeof rec)&&s.state==WK_REVOKED);
        uint64_t high=l.high;l.fail=0;boot(&l,&s,&c);
        assert(wc_create(rec,&profile,secret,sizeof secret-1,&c)&&counter(rec)==high);
        cases++;
    }
    init(&l);boot(&l,&s,&c);
    assert(wc_create(rec,&profile,secret,sizeof secret-1,&c));
    for(unsigned bit=0;bit<WC_SIZE*8;bit++){
        rec[bit/8]^=(uint8_t)(1u<<(bit%8));
        assert(!wc_use(rec,sizeof rec,&profile,&c,consume,&l)&&!l.delivered);
        assert(s.state==WK_ACTIVE);rec[bit/8]^=(uint8_t)(1u<<(bit%8));cases++;
    }
    assert(wc_use(rec,sizeof rec,&profile,&c,consume,&l));cases++;
    /* Rotation invalidates the old scope and old ciphertext under new key. */
    l.binding.epoch++;l.binding.key[0]++;l.key[0]^=0x80;l.high=0;
    assert(!wc_use(rec,sizeof rec,&profile,&c,consume,&l)&&s.state==WK_REVOKED);
    boot(&l,&s,&c);
    assert(!wc_use(saved,sizeof saved,&profile,&c,consume,&l));
    assert(!wc_use(rec,sizeof rec,&profile,&c,consume,&l));
    assert(wc_create(rec,&profile,secret,sizeof secret-1,&c)&&counter(rec)==0);
    assert(wc_use(rec,sizeof rec,&profile,&c,consume,&l));cases++;
    l.fail=4;
    assert(!wc_use(rec,sizeof rec,&profile,&c,consume,&l)&&s.state==WK_REVOKED);cases++;
    wk_revoke(&s);wc_wipe(l.key,sizeof l.key);
    printf("WLAN credential lifecycle: %u cases PASS\n",cases);
}
