/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_CREDENTIAL_RECORD_H
#define EXO_WLAN_CREDENTIAL_RECORD_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
/* Offline envelope. Provider owns the device-local AES-256 key and
 * guarantees a unique 96-bit nonce for every seal under that key,
 * including after reboot. No key export, storage or radio operations. */
#define WC_HEADER 72u
#define WC_NONCE 12u
#define WC_BODY 64u
#define WC_TAG 16u
#define WC_SIZE (WC_HEADER+WC_NONCE+WC_BODY+WC_TAG)
enum wc_security { WC_WPA2_PERSONAL=1 };
struct wc_profile {
    uint8_t network[16],credential[16],ssid[32];
    unsigned ssid_len,security;
};
struct wc_crypto {
    void *ctx;
    int (*nonce)(void *,uint8_t[WC_NONCE]);
    int (*seal)(void *,const uint8_t[WC_NONCE],const uint8_t[WC_HEADER],
                const uint8_t[WC_BODY],uint8_t[WC_BODY],uint8_t[WC_TAG]);
    int (*open)(void *,const uint8_t[WC_NONCE],const uint8_t[WC_HEADER],
                const uint8_t[WC_BODY],const uint8_t[WC_TAG],uint8_t[WC_BODY]);
};
static inline void wc_wipe(void *p,size_t n)
{
    volatile uint8_t *b=p;while(n--)*b++=0;
}
static inline int wc_nonzero(const uint8_t *p,size_t n)
{
    unsigned v=0;while(n--)v|=*p++;return v!=0;
}
static inline int wc_header(const struct wc_profile *p,uint8_t b[WC_HEADER])
{
    if(!p||p->security!=WC_WPA2_PERSONAL||!p->ssid_len||p->ssid_len>32||
       !wc_nonzero(p->network,16)||!wc_nonzero(p->credential,16))return 0;
    for(unsigned i=p->ssid_len;i<32;i++)if(p->ssid[i])return 0;
    memset(b,0,WC_HEADER);memcpy(b,"WCR1",4);b[4]=1;b[5]=(uint8_t)p->security;
    b[6]=(uint8_t)p->ssid_len;
    memcpy(b+8,p->network,16);memcpy(b+24,p->credential,16);memcpy(b+40,p->ssid,32);
    return 1;
}
static inline int wc_password(const uint8_t *p,size_t n)
{
    if(!p||n<8||n>63)return 0;
    for(size_t i=0;i<n;i++)if(p[i]<32||p[i]>126)return 0;
    return 1;
}
static inline int wc_create(uint8_t out[WC_SIZE],const struct wc_profile *profile,
    const uint8_t *secret,size_t n,const struct wc_crypto *crypto)
{
    if(!out||!wc_password(secret,n)||!crypto||!crypto->nonce||!crypto->seal)return 0;
    uint8_t b[WC_SIZE]={0},plain[WC_BODY]={0};
    int ok=0;
    if(wc_header(profile,b)){
        plain[0]=(uint8_t)n;memcpy(plain+1,secret,n);
        ok=crypto->nonce(crypto->ctx,b+WC_HEADER)==1&&
            crypto->seal(crypto->ctx,b+WC_HEADER,b,plain,
                         b+WC_HEADER+WC_NONCE,b+WC_HEADER+WC_NONCE+WC_BODY)==1;
        if(ok)memcpy(out,b,sizeof b);
    }
    wc_wipe(plain,sizeof plain);wc_wipe(b,sizeof b);return ok;
}
typedef int (*wc_consumer)(void *,const uint8_t *,size_t);
/* Consumer is trusted, synchronous and must not retain plaintext pointer.
 * No output released until authenticated decryption and canonical padding
 * validation. Caller serializes and separately verifies selected network.
 * This does not prevent replay of an older valid record for the same IDs. */
static inline int wc_use(const uint8_t *b,size_t size,const struct wc_profile *profile,
    const struct wc_crypto *crypto,wc_consumer consume,void *ctx)
{
    if(!b||size!=WC_SIZE||!crypto||!crypto->open||!consume)return 0;
    uint8_t header[WC_HEADER],plain[WC_BODY]={0};
    if(!wc_header(profile,header)||memcmp(header,b,WC_HEADER))return 0;
    int ok=crypto->open(crypto->ctx,b+WC_HEADER,header,b+WC_HEADER+WC_NONCE,
                        b+WC_HEADER+WC_NONCE+WC_BODY,plain)==1;
    size_t n=plain[0];
    if(ok&&wc_password(plain+1,n)){
        unsigned pad=0;for(size_t i=n+1;i<WC_BODY;i++)pad|=plain[i];
        ok=!pad&&consume(ctx,plain+1,n)==1;
    }else ok=0;
    wc_wipe(plain,sizeof plain);return ok;
}
#endif
