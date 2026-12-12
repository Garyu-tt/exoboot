#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../bdk/net/meapi_fw_manifest.h"
/* OpenSSL public SHA256 ABI, linked to existing libcrypto.
 * Declaration permits host SDKs with runtime library but no headers. */
extern unsigned char *SHA256(const unsigned char *,size_t,unsigned char *);
static int sha(const uint8_t *p,size_t n,uint8_t out[32])
{
    return SHA256(p,n,out)==out;
}
int main(void)
{
    const uint8_t abc[32]={0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,
        0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,0xb0,0x03,0x61,0xa3,
        0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
    uint8_t digest[32];assert(sha((const uint8_t *)"abc",3,digest)&&!memcmp(digest,abc,32));
    uint8_t fw[]={1,2,3,4},nv[]={'a','=','1',0,0,0,0,0,2,0,253,255},reg[]={5,6,7};
    struct fb_blob blobs[FB_COUNT]={{fw,sizeof fw},{nv,sizeof nv},{reg,sizeof reg}};
    uint8_t p[FB_MANIFEST_SIZE]={0},pin[32],testpin[32];
    memcpy(p,"FWM1",4);p[4]=1;p[8]=1;p[24]=123;p[28]=2;
    p[30]=0xe4;p[31]=0x14;p[32]=0x34;p[33]=0x12;p[40]=64;
    for(unsigned i=0;i<FB_COUNT;i++){
        uint8_t *q=p+44+i*36;q[0]=blobs[i].size;
        assert(sha(blobs[i].data,blobs[i].size,q+4));
    }
    assert(sha(p,sizeof p,pin));
    struct fb_manifest m,old;
    assert(fb_manifest_decode(p,sizeof p,pin,sha,&m));
    assert(fb_check(&m,&m.identity,blobs,sha));old=m;
    for(unsigned k=0;k<sizeof p*8;k++){
        p[k/8]^=1u<<(k%8);
        assert(!fb_manifest_decode(p,sizeof p,pin,sha,&m));
        assert(!memcmp(&m,&old,sizeof m));p[k/8]^=1u<<(k%8);
    }
    for(unsigned k=0;k<sizeof p;k++)assert(!fb_manifest_decode(p,k,pin,sha,&m));
    p[43]=1;assert(sha(p,sizeof p,testpin));
    assert(!fb_manifest_decode(p,sizeof p,testpin,sha,&m));p[43]=0;
    for(unsigned i=0;i<FB_COUNT;i++){
        uint8_t *b=i==0?fw:i==1?nv:reg;
        b[0]^=1;assert(!fb_check(&m,&m.identity,blobs,sha));b[0]^=1;
    }
    puts("FWM1 real SHA-256: known vector, 1216 bit flips, 152 truncations and bundle PASS");
}
