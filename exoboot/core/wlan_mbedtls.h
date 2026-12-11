/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_MBEDTLS_H
#define EXO_WLAN_MBEDTLS_H
#include "wlan_credential_record.h"
#include <mbedtls/gcm.h>
/* Reference adapter accepts a trusted caller's transient key. No hardware
 * key provider or nonce allocator. Table-based AES is not side-channel
 * qualified. Caller owns serialization, key lifetime and nonaliasing. */
static inline int wc_mbedtls_seal(const uint8_t key[32],const uint8_t iv[WC_NONCE],
    const uint8_t aad[WC_HEADER],const uint8_t in[WC_BODY],
    uint8_t out[WC_BODY],uint8_t tag[WC_TAG])
{
    if(!key||!iv||!aad||!in||!out||!tag)return 0;
    mbedtls_gcm_context c;
    uint8_t tmp[WC_BODY],t[WC_TAG];
    mbedtls_gcm_init(&c);
    int ok=mbedtls_gcm_setkey(&c,MBEDTLS_CIPHER_ID_AES,key,256)==0&&
        mbedtls_gcm_crypt_and_tag(&c,MBEDTLS_GCM_ENCRYPT,WC_BODY,iv,WC_NONCE,
            aad,WC_HEADER,in,tmp,WC_TAG,t)==0;
    if(ok){memcpy(out,tmp,sizeof tmp);memcpy(tag,t,sizeof t);}
    mbedtls_gcm_free(&c);wc_wipe(&c,sizeof c);wc_wipe(tmp,sizeof tmp);wc_wipe(t,sizeof t);
    return ok;
}
static inline int wc_mbedtls_open(const uint8_t key[32],const uint8_t iv[WC_NONCE],
    const uint8_t aad[WC_HEADER],const uint8_t in[WC_BODY],
    const uint8_t tag[WC_TAG],uint8_t out[WC_BODY])
{
    if(!key||!iv||!aad||!in||!tag||!out)return 0;
    mbedtls_gcm_context c;
    uint8_t tmp[WC_BODY];
    mbedtls_gcm_init(&c);
    int ok=mbedtls_gcm_setkey(&c,MBEDTLS_CIPHER_ID_AES,key,256)==0&&
        mbedtls_gcm_auth_decrypt(&c,WC_BODY,iv,WC_NONCE,aad,WC_HEADER,
            tag,WC_TAG,in,tmp)==0;
    if(ok)memcpy(out,tmp,sizeof tmp);
    mbedtls_gcm_free(&c);wc_wipe(&c,sizeof c);wc_wipe(tmp,sizeof tmp);
    return ok;
}
#endif
