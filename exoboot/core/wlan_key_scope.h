/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_KEY_SCOPE_H
#define EXO_WLAN_KEY_SCOPE_H
#include "wlan_nonce.h"
#include "wlan_credential_record.h"
/* Offline contract: backend owns nonexportable dedicated keys, durable
 * nonce reservation and authenticated current device/key metadata.
 * It must atomically check binding at each crypto operation. No actual
 * hardware keys, keyslot writes, provisioning or persistent backend here.
 * Serialized caller; no reentry, cloned scopes or live RAM restoration. */
struct wk_binding {
    uint8_t device[16],key[WN_ID];
    uint64_t epoch;
};
struct wk_ops {
    int (*current)(void *,struct wk_binding *);
    int (*seal)(void *,const struct wk_binding *,const uint8_t *,
        const uint8_t *,const uint8_t *,uint8_t *,uint8_t *);
    /* 1 authenticated, 0 invalid record, negative infrastructure failure. */
    int (*open)(void *,const struct wk_binding *,const uint8_t *,
        const uint8_t *,const uint8_t *,const uint8_t *,uint8_t *);
};
enum wk_state { WK_EMPTY,WK_ACTIVE,WK_REVOKED };
struct wk_scope {
    const struct wk_ops *ops;
    void *ctx;
    struct wk_binding binding;
    struct wn_lease lease;
    uint8_t pending[WC_NONCE];
    unsigned issued;
    enum wk_state state;
};
static inline int wk_same(const struct wk_binding *a,const struct wk_binding *b)
{
    return a->epoch==b->epoch&&!memcmp(a->device,b->device,16)&&
        !memcmp(a->key,b->key,WN_ID);
}
static inline void wk_revoke(struct wk_scope *s)
{
    if(!s)return;
    wc_wipe(s,sizeof *s);s->state=WK_REVOKED;
}
static inline int wk_check(struct wk_scope *s)
{
    if(!s||s->state!=WK_ACTIVE)return 0;
    struct wk_binding now={0};
    if(s->ops->current(s->ctx,&now)!=1||!wk_same(&now,&s->binding)){
        wk_revoke(s);return 0;
    }
    return 1;
}
static inline int wk_bind(struct wk_scope *s,const struct wk_ops *ops,
    const struct wn_ops *nonce_ops,void *ctx,const uint8_t device[16])
{
    if(!s||s->state!=WK_EMPTY||!device||!wc_nonzero(device,16)||
       !ops||!ops->current||!ops->seal||!ops->open)return 0;
    struct wk_binding b={0};
    if(ops->current(ctx,&b)!=1||!b.epoch||!wc_nonzero(b.key,WN_ID)||
       memcmp(device,b.device,16)||!wn_bind(&s->lease,nonce_ops,ctx,b.key)){
        wk_revoke(s);return 0;
    }
    s->ops=ops;s->ctx=ctx;s->binding=b;s->state=WK_ACTIVE;
    return wk_check(s);
}
static inline int wk_nonce(void *ctx,uint8_t out[WC_NONCE])
{
    struct wk_scope *s=ctx;
    if(!out||!wk_check(s)||s->issued)return 0;
    if(!wn_next(&s->lease,s->pending)||!wk_check(s)){
        wk_revoke(s);return 0;
    }
    s->issued=1;memcpy(out,s->pending,WC_NONCE);return 1;
}
static inline int wk_seal(void *ctx,const uint8_t iv[WC_NONCE],
    const uint8_t aad[WC_HEADER],const uint8_t in[WC_BODY],
    uint8_t out[WC_BODY],uint8_t tag[WC_TAG])
{
    struct wk_scope *s=ctx;
    if(!wk_check(s)||!s->issued)return 0;
    /* Burn reservation before attempting encryption, including bad args. */
    int match=iv&&!memcmp(iv,s->pending,WC_NONCE);
    s->issued=0;wc_wipe(s->pending,sizeof s->pending);
    if(!match||!aad||!in||!out||!tag)return 0;
    uint8_t b[WC_BODY]={0},t[WC_TAG]={0};
    int ok=s->ops->seal(s->ctx,&s->binding,iv,aad,in,b,t)==1;
    if(!ok)wk_revoke(s);
    ok=ok&&wk_check(s);
    if(ok){memcpy(out,b,sizeof b);memcpy(tag,t,sizeof t);}
    wc_wipe(b,sizeof b);wc_wipe(t,sizeof t);return ok;
}
static inline int wk_open(void *ctx,const uint8_t iv[WC_NONCE],
    const uint8_t aad[WC_HEADER],const uint8_t in[WC_BODY],
    const uint8_t tag[WC_TAG],uint8_t out[WC_BODY])
{
    struct wk_scope *s=ctx;
    if(!wk_check(s)||s->issued||!iv||memcmp(iv,"WCR1",4)||!aad||!in||!tag||!out)return 0;
    uint8_t b[WC_BODY]={0};
    int r=s->ops->open(s->ctx,&s->binding,iv,aad,in,tag,b);
    if(r<0)wk_revoke(s);
    int ok=wk_check(s)&&r==1;
    if(ok)memcpy(out,b,sizeof b);
    wc_wipe(b,sizeof b);return ok;
}
#endif
