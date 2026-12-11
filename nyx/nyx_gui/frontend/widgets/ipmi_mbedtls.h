/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_IPMI_MBEDTLS_H
#define EXO_IPMI_MBEDTLS_H
#include "ipmi_verifier.h"
#include <mbedtls/pkcs5.h>
#include "../../../../exoboot/core/ipmi_mbedtls_memory.h"

/* Vetted library adapter. Caller supplies a separately qualified RNG.
 * The pinned allocator scope is exclusive and synchronous.
 * Firmware integration and entropy are not yet qualified. */
static inline int iv_mbedtls_derive(void *ctx,const unsigned char *pw,size_t n,
    const unsigned char *salt,size_t sn,uint32_t rounds,unsigned char *out,size_t dn)
{
    (void)ctx;
    if(!iv_password(pw,n)||!salt||sn!=IV_SALT||rounds!=IV_ROUNDS||
       !out||dn!=IV_DIGEST)return 0;
    if(!exo_iv_memory_begin())return 0;
    unsigned char tmp[IV_DIGEST]={0};
    int ok=mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256,pw,n,salt,sn,rounds,
        IV_DIGEST,tmp)==0;
    if(!exo_iv_memory_end())ok=0;
    if(ok)memcpy(out,tmp,sizeof tmp);
    ce_zero(tmp,sizeof tmp);
    return ok;
}
#endif
