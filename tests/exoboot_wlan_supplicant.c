/* SPDX-License-Identifier: GPL-2.0-only */
/* Host-only interop fixture. No radio, interface, socket or actual secret. */
#include "utils/includes.h"
#include "utils/common.h"
#include "utils/module_tests.h"
#include "utils/wpa_debug.h"
#include "utils/eloop.h"
#include "crypto/random.h"
#include "crypto/sha1.h"
#include "../exoboot/core/wlan_mbedtls.h"
#include <assert.h>
void openssl_load_legacy_provider(void);

struct fixture {
    unsigned calls,nonce_used;
    struct wc_profile profile;
    uint8_t key[32],pmk[32];
};
static int nonce(void *ctx,uint8_t iv[WC_NONCE])
{
    struct fixture *f=ctx;
    if(f->nonce_used++)return 0;
    memset(iv,0,WC_NONCE);iv[0]=1;return 1;
}
static int seal(void *ctx,const uint8_t *iv,const uint8_t *aad,
    const uint8_t *in,uint8_t *out,uint8_t *tag)
{
    struct fixture *f=ctx;
    return wc_mbedtls_seal(f->key,iv,aad,in,out,tag);
}
static int open_record(void *ctx,const uint8_t *iv,const uint8_t *aad,
    const uint8_t *in,const uint8_t *tag,uint8_t *out)
{
    struct fixture *f=ctx;
    return wc_mbedtls_open(f->key,iv,aad,in,tag,out);
}
static int derive(void *ctx,const uint8_t *secret,size_t n)
{
    struct fixture *f=ctx;
    char pass[64]={0};uint8_t pmk[32]={0};
    if(!wc_password(secret,n))return 0;
    memcpy(pass,secret,n);
    int ok=pbkdf2_sha1(pass,f->profile.ssid,f->profile.ssid_len,4096,pmk,sizeof pmk)==0;
    if(ok){memcpy(f->pmk,pmk,sizeof pmk);f->calls++;}
    wc_wipe(pass,sizeof pass);wc_wipe(pmk,sizeof pmk);return ok;
}
static void record_test(void)
{
    /* Public IEEE 802.11i example, not a user's Wi-Fi credentials. */
    static const uint8_t expected[32]={
        0xf4,0x2c,0x6f,0xc5,0x2d,0xf0,0xeb,0xef,0x9e,0xbb,0x4b,0x90,0xb3,0x8a,0x5f,0x90,
        0x2e,0x83,0xfe,0x1b,0x13,0x5a,0x70,0xe2,0x3a,0xed,0x76,0x2e,0x97,0x10,0xa1,0x2e
    };
    struct fixture f={.profile={.network={1},.credential={2},.ssid={'I','E','E','E'},
        .ssid_len=4,.security=WC_WPA2_PERSONAL},.key={1}};
    struct wc_crypto crypto={&f,nonce,seal,open_record};
    uint8_t record[WC_SIZE],changed[WC_SIZE];
    assert(wc_create(record,&f.profile,(const uint8_t *)"password",8,&crypto));
    assert(wc_use(record,sizeof record,&f.profile,&crypto,derive,&f));
    assert(f.calls==1&&!memcmp(f.pmk,expected,sizeof expected));
    wc_wipe(f.pmk,sizeof f.pmk);
    /* Each modified byte must be rejected before any derivation. */
    for(size_t i=0;i<sizeof record;i++){
        memcpy(changed,record,sizeof changed);changed[i]^=1;
        assert(!wc_use(changed,sizeof changed,&f.profile,&crypto,derive,&f));
        assert(f.calls==1&&!wc_nonzero(f.pmk,sizeof f.pmk));
    }
    struct wc_profile other=f.profile;other.ssid[0]='X';
    assert(!wc_use(record,sizeof record,&other,&crypto,derive,&f));
    assert(f.calls==1);
    wc_wipe(&f,sizeof f);wc_wipe(record,sizeof record);wc_wipe(changed,sizeof changed);
    printf("WCR1 + upstream WPA2 PMK: %u cases PASS\n",(unsigned)WC_SIZE+2);
}
int main(void)
{
    wpa_debug_level=MSG_WARNING;
    wpa_debug_show_keys=0;
    openssl_load_legacy_provider();
    if(eloop_init())return 2;
    random_init(NULL);
    int result=wpas_module_tests();
    if(!result)record_test();
    random_deinit();eloop_destroy();
    puts(result?"Upstream module tests FAIL":"Upstream module tests PASS");
    return result?1:0;
}
