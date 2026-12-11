/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/widgets/ipmi_verifier.h"
#ifdef IV_MBEDTLS
#include "../nyx/nyx_gui/frontend/widgets/ipmi_mbedtls.h"
#endif
#ifdef IV_OPENSSL
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif
static unsigned fail,random_calls,kdf_calls;
static int rng(void *ctx,unsigned char *out,size_t n)
{
    (void)ctx;random_calls++;assert(n==16);
    for(unsigned i=0;i<n;i++)out[i]=fail==2?0:(unsigned char)(i+1);
    return fail!=1;
}
static int derive(void *ctx,const unsigned char *pw,size_t n,const unsigned char *salt,
    size_t sn,uint32_t rounds,unsigned char *out,size_t dn)
{
    (void)ctx;kdf_calls++;assert(sn==16&&rounds==600000&&dn==32);
    memset(out,0,dn);
    if(fail==3)return 0;
    if(fail==4)return 1;
#ifdef IV_OPENSSL
    return PKCS5_PBKDF2_HMAC((const char *)pw,(int)n,salt,(int)sn,(int)rounds,
        EVP_sha256(),(int)dn,out);
#elif defined(IV_MBEDTLS)
    return iv_mbedtls_derive(NULL,pw,n,salt,sn,rounds,out,dn);
#else
    /* Noncryptographic fixture only for architecture-independent contract tests. */
    for(size_t i=0;i<dn;i++)out[i]=pw[i%n]^salt[i%sn]^(unsigned char)i;
    return 1;
#endif
}
#ifdef IV_OPENSSL
static int real_random(void *ctx,unsigned char *out,size_t n)
{
    (void)ctx;return RAND_bytes(out,(int)n)==1;
}
#endif
int main(void)
{
    const char user[33]="Admin_1",other[33]="Other";
    const unsigned char pw[]="synthetic-passphrase",wrong[]="synthetic-password";
    struct iv_provider p={rng,derive,NULL};
    unsigned char b[IV_SIZE],old[IV_SIZE];
    unsigned cases=0;
    assert(iv_create(b,user,pw,sizeof pw-1,&p));
    assert(iv_valid(b,sizeof b)&&iv_verify(b,sizeof b,user,pw,sizeof pw-1,&p));
    assert(!iv_verify(b,sizeof b,other,pw,sizeof pw-1,&p));
    assert(!iv_verify(b,sizeof b,user,wrong,sizeof wrong-1,&p));
#if defined(IV_OPENSSL) || defined(IV_MBEDTLS)
    static const unsigned char expected[32]={0x3c,0x19,0xff,0x2e,0x1b,0x92,0xce,0x8c,0x17,0xc3,0x49,0x5c,0x8e,0x6a,0x93,0x16,0x46,0x38,0x9f,0xc8,0x8a,0x0d,0xef,0x83,0x5e,0x46,0x67,0x26,0x41,0xcc,0xb4,0xa8};
    assert(!memcmp(expected,b+28,32));
#endif
    memcpy(old,b,sizeof b);
    for(unsigned n=0;n<IV_SIZE;n++){
        assert(!iv_valid(b,n));cases++;
    }
    for(unsigned i=0;i<12;i++)for(unsigned bit=0;bit<8;bit++){
        b[i]^=(unsigned char)(1u<<bit);
        assert(!iv_valid(b,sizeof b));b[i]^=(unsigned char)(1u<<bit);cases++;
    }
    for(unsigned i=93;i<96;i++)for(unsigned bit=0;bit<8;bit++){
        b[i]^=(unsigned char)(1u<<bit);
        assert(!iv_valid(b,sizeof b));b[i]^=(unsigned char)(1u<<bit);cases++;
    }
    for(unsigned i=1;i<=4;i++){
        fail=i;assert(!iv_create(b,user,pw,sizeof pw-1,&p));
        assert(!memcmp(b,old,sizeof b));cases++;
    }
    fail=3;assert(!iv_verify(b,sizeof b,user,pw,sizeof pw-1,&p));fail=0;
    unsigned before=kdf_calls;
    b[8]^=1;assert(!iv_verify(b,sizeof b,user,pw,sizeof pw-1,&p));b[8]^=1;
    assert(kdf_calls==before);
    memset(b+12,0,16);assert(!iv_valid(b,sizeof b));
    memcpy(b,old,sizeof b);memset(b+28,0,32);assert(!iv_valid(b,sizeof b));
    memcpy(b,old,sizeof b);b[92]=1;assert(!iv_valid(b,sizeof b));
    assert(!iv_create(b,user,pw,11,&p));assert(!iv_create(b,user,pw,65,&p));
#ifdef IV_OPENSSL
    p.random=real_random;
    assert(iv_create(b,user,pw,sizeof pw-1,&p));
    assert(iv_create(old,user,pw,sizeof pw-1,&p));
    assert(memcmp(b+12,old+12,IV_SALT)&&memcmp(b+28,old+28,IV_DIGEST));
    assert(iv_verify(b,sizeof b,user,pw,sizeof pw-1,&p));
    assert(iv_verify(old,sizeof old,user,pw,sizeof pw-1,&p));
    puts("OpenSSL CSPRNG and PBKDF2 round-trip PASS");
#endif
    printf("IPMI verifier: %u enumerated cases PASS (%u provider calls)\n",cases,kdf_calls);
}
