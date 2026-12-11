/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include "../exoboot/core/wlan_credential_record.h"
struct fixture { uint8_t key[32]; unsigned fail,opens,calls; };
static int nonce(void *ctx,uint8_t out[12])
{
    struct fixture *f=ctx;
    return !f->fail&&RAND_bytes(out,12)==1;
}
static int seal(void *ctx,const uint8_t iv[12],const uint8_t aad[72],
    const uint8_t in[64],uint8_t out[64],uint8_t tag[16])
{
    struct fixture *f=ctx;int n=0,z=0;uint8_t tmp[80];
    EVP_CIPHER_CTX *c=EVP_CIPHER_CTX_new();if(!c)return 0;
    int ok=EVP_EncryptInit_ex(c,EVP_aes_256_gcm(),NULL,f->key,iv)==1&&
        EVP_EncryptUpdate(c,NULL,&n,aad,72)==1&&
        EVP_EncryptUpdate(c,tmp,&n,in,64)==1&&n==64&&
        EVP_EncryptFinal_ex(c,tmp+n,&z)==1&&z==0&&
        EVP_CIPHER_CTX_ctrl(c,EVP_CTRL_GCM_GET_TAG,16,tag)==1;
    if(ok)memcpy(out,tmp,64);
    EVP_CIPHER_CTX_free(c);wc_wipe(tmp,sizeof tmp);return ok;
}
static int open_record(void *ctx,const uint8_t iv[12],const uint8_t aad[72],
    const uint8_t in[64],const uint8_t tag[16],uint8_t out[64])
{
    struct fixture *f=ctx;f->opens++;int n=0,z=0;uint8_t tmp[80],t[16];
    memcpy(t,tag,16);
    EVP_CIPHER_CTX *c=EVP_CIPHER_CTX_new();if(!c)return 0;
    int ok=EVP_DecryptInit_ex(c,EVP_aes_256_gcm(),NULL,f->key,iv)==1&&
        EVP_DecryptUpdate(c,NULL,&n,aad,72)==1&&
        EVP_DecryptUpdate(c,tmp,&n,in,64)==1&&n==64&&
        EVP_CIPHER_CTX_ctrl(c,EVP_CTRL_GCM_SET_TAG,16,t)==1&&
        EVP_DecryptFinal_ex(c,tmp+n,&z)==1&&z==0;
    if(ok)memcpy(out,tmp,64);
    EVP_CIPHER_CTX_free(c);wc_wipe(tmp,sizeof tmp);return ok;
}
static unsigned expected_length;
static int consume(void *ctx,const uint8_t *p,size_t n)
{
    struct fixture *f=ctx;f->calls++;
    assert(n==expected_length);
    for(size_t i=0;i<n;i++)assert(p[i]=='x');
    return !f->fail;
}
int main(void)
{
    struct fixture f={0};
    assert(RAND_bytes(f.key,32)==1);
    struct wc_crypto c={&f,nonce,seal,open_record};
    struct wc_profile p={.network={1},.credential={2},.ssid={'l','a','b'},.ssid_len=3,.security=WC_WPA2_PERSONAL};
    uint8_t b[WC_SIZE],old[WC_SIZE],pw[64];memset(pw,'x',64);
    unsigned cases=0;
    for(unsigned n=0;n<=64;n++){
        memset(b,0xa5,sizeof b);memcpy(old,b,sizeof b);expected_length=n;
        int ok=n>=8&&n<=63;
        assert(wc_create(b,&p,pw,n,&c)==ok);
        if(ok)assert(wc_use(b,sizeof b,&p,&c,consume,&f));
        else assert(!memcmp(b,old,sizeof b));
        cases++;
    }
    expected_length=16;assert(wc_create(b,&p,pw,16,&c));memcpy(old,b,sizeof b);
    unsigned calls=f.calls;
    for(unsigned bit=0;bit<WC_SIZE*8;bit++){
        b[bit/8]^=(uint8_t)(1u<<(bit%8));
        assert(!wc_use(b,sizeof b,&p,&c,consume,&f)&&f.calls==calls);
        b[bit/8]^=(uint8_t)(1u<<(bit%8));cases++;
    }
    for(unsigned n=0;n<WC_SIZE;n++){
        assert(!wc_use(b,n,&p,&c,consume,&f)&&f.calls==calls);cases++;
    }
    for(unsigned i=0;i<3;i++){
        struct wc_profile q=p;
        if(i==0)q.network[0]++;
        if(i==1)q.credential[0]++;
        if(i==2)q.ssid[0]++;
        assert(!wc_use(b,sizeof b,&q,&c,consume,&f)&&f.calls==calls);cases++;
    }
    f.key[0]^=1;assert(!wc_use(b,sizeof b,&p,&c,consume,&f)&&f.calls==calls);f.key[0]^=1;cases++;
    f.fail=1;assert(!wc_create(b,&p,pw,16,&c)&&!memcmp(b,old,sizeof b));f.fail=0;cases++;
    /* Valid AEAD tag is insufficient for noncanonical plaintext. */
    uint8_t plain[64]={0};plain[0]=255;
    assert(nonce(&f,b+72)&&seal(&f,b+72,b,plain,b+84,b+148));
    assert(!wc_use(b,sizeof b,&p,&c,consume,&f)&&f.calls==calls);cases++;
    plain[0]=8;memset(plain+1,'x',8);plain[63]=1;
    assert(nonce(&f,b+72)&&seal(&f,b+72,b,plain,b+84,b+148));
    assert(!wc_use(b,sizeof b,&p,&c,consume,&f)&&f.calls==calls);cases++;
    assert(wc_create(b,&p,pw,16,&c));assert(wc_use(b,sizeof b,&p,&c,consume,&f));cases++;
    wc_wipe(f.key,sizeof f.key);
    printf("WLAN credential envelope: %u cases PASS\n",cases);
}
