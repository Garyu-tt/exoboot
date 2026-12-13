#include "../exoboot/remote/meapi_admin.h"
#include "../exoboot/remote/linux_direct14_assets.h"
#include <openssl/sha.h>
#include <assert.h>
#include <stdio.h>
static int sha(void *out,const void *p,uint32_t n){return SHA256(p,n,out)?0:1;}
int main(void){
    uint8_t key[32],nonce[32],p[512],tag[32];
    for(unsigned i=0;i<32;i++){key[i]=i;nonce[i]=i+32;}
    memcpy(p,"abcd",4);
    assert(ma_tag(sha,key,nonce,7,9,p,4,tag));
    for(unsigned i=0;i<32;i++)printf("%02x",tag[i]);
    puts("");
    memcpy(p+4,tag,32);
    assert(ma_verify(sha,key,nonce,7,9,p,36));
    assert(!ma_verify(sha,key,nonce,7,10,p,36));
    assert(!ma_verify(sha,key,nonce,8,9,p,36));
    for(unsigned i=0;i<36;i++){p[i]^=1;assert(!ma_verify(sha,key,nonce,7,9,p,36));p[i]^=1;}
    nonce[0]^=1;assert(!ma_verify(sha,key,nonce,7,9,p,36));
    assert(!ma_verify(sha,key,nonce,7,9,p,35));
    assert(!ma_image_valid(p,0x9f));memcpy(p+0x98,"GCTC",4);p[0x9f]=EXO_NYX_TAG;assert(ma_image_valid(p,0xa0));
    assert(ma_chunk_valid(0,472,0,500));assert(!ma_chunk_valid(1,472,0,500));
    assert(!ma_chunk_valid(0,473,0,500));assert(!ma_chunk_valid(500,1,500,500));
    assert(!ma_chunk_valid(501,1,501,500));
    assert(MA_LD14_ASSET_STATUS==0x214&&MA_LD14_ASSET_BEGIN==0x215&&
           MA_LD14_ASSET_DATA==0x216&&MA_LD14_ASSET_FINISH==0x217&&
           MA_LD14_ASSET_ABORT==0x218);
    assert(LINUX_DIRECT14_ASSET_MAX_CHUNK==MA_MAX_BODY-8);
    assert(ma_r228_quarantine_allowed(MA_R228_STATUS));
    assert(ma_r228_quarantine_allowed(MA_R228_READ));
    for(uint32_t op=MA_CHALLENGE;op<=MA_R228_READ;op++)
        if(op!=MA_R228_STATUS&&op!=MA_R228_READ)
            assert(!ma_r228_quarantine_allowed(op));
    puts("HMAC tampering, replay, bounds PASS");
}
