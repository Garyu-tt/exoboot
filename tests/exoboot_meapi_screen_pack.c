#include "../exoboot/remote/meapi_screen_pack.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <lz4.h>
static uint8_t src[MS_SIZE],dst[MS_SIZE],out[MS_SIZE];
int main(int argc,char **argv){
    void *state=malloc(LZ4_sizeofState());assert(state);
    for(size_t i=0;i<MS_SIZE;i++)src[i]=(uint8_t)((i/1280+i%4)&255);
    size_t n=msp_pack(src,dst,sizeof dst,state,LZ4_compress_fast_extState);
    assert(n>0&&n<MS_SIZE);
    size_t off=0,raw_off=0;
    while(off<n){
        uint32_t raw=exo_cmd_get(dst+off),len=exo_cmd_get(dst+off+4);off+=8;
        assert(raw<=MSP_BLOCK&&len<=raw&&len<=n-off&&raw<=MS_SIZE-raw_off);
        if(len==raw)memcpy(out+raw_off,dst+off,raw);
        else assert(LZ4_decompress_safe((char*)dst+off,(char*)out+raw_off,len,raw)==(int)raw);
        off+=len;raw_off+=raw;
    }
    assert(raw_off==MS_SIZE&&!memcmp(src,out,MS_SIZE));
    if(argc==2){FILE *f=fopen(argv[1],"wb");assert(f);assert(fwrite(dst,1,n,f)==n);assert(!fclose(f));}
    uint32_t rng=12345;
    for(size_t i=0;i<MS_SIZE;i++){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;src[i]=(uint8_t)rng;}
    assert(!msp_pack(src,dst,sizeof dst,state,LZ4_compress_fast_extState));
    free(state);printf("LZ4 roundtrip/fallback PASS: %zu bytes\n",n);
}
