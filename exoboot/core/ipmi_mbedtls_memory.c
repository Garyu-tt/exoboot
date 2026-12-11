/* SPDX-License-Identifier: GPL-2.0-only */
#include "ipmi_mbedtls_memory.h"
#include <mbedtls/sha256.h>
#include <mbedtls/platform_util.h>
/* Exact typed objects for the two allocation shapes in pinned md.c.
 * Do not silently expand this to support unrelated crypto modules. */
static mbedtls_sha256_context sha;
static unsigned char hmac[128];
static unsigned active,used,fault;
int exo_iv_memory_begin(void)
{
    if(active)return 0;
    mbedtls_platform_zeroize(&sha,sizeof sha);
    mbedtls_platform_zeroize(hmac,sizeof hmac);
    active=1;used=0;fault=0;return 1;
}
int exo_iv_memory_end(void)
{
    if(!active)return 0;
    int ok=!fault&&!used;
    mbedtls_platform_zeroize(&sha,sizeof sha);
    mbedtls_platform_zeroize(hmac,sizeof hmac);
    active=used=fault=0;return ok;
}
void *exo_iv_calloc(size_t n,size_t size)
{
    if(!active||fault)return NULL;
    if(n==1&&size==sizeof sha&&!(used&1u)){
        used|=1u;mbedtls_platform_zeroize(&sha,sizeof sha);return &sha;
    }
    if(n==2&&size==64&&!(used&2u)){
        used|=2u;mbedtls_platform_zeroize(hmac,sizeof hmac);return hmac;
    }
    fault=1;return NULL;
}
void exo_iv_free(void *ptr)
{
    if(!ptr||!active)return;
    if(ptr==&sha&&(used&1u)){
        mbedtls_platform_zeroize(&sha,sizeof sha);used&=~1u;
    }else if(ptr==hmac&&(used&2u)){
        mbedtls_platform_zeroize(hmac,sizeof hmac);used&=~2u;
    }else fault=1;
}
