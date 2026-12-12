#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <lz4.h>
#include "../exoboot/remote/meapi_delta.h"
static uint8_t base[MS_SIZE],frame[MS_SIZE],out[MS_SIZE],decoded[MD_BLOCK];
int main(int argc,char **argv){
    void *state=malloc(LZ4_sizeofState());assert(state);
    size_t n=md_pack2(base,frame,out,sizeof out,state,LZ4_compress_fast_extState);
    assert(n==8&&exo_cmd_get(out)==MD_MAGIC2&&!exo_cmd_get(out+4));
    memset(frame,65,MD_BLOCK);memset(frame+MS_SIZE-MD_BLOCK,66,MD_BLOCK);
    n=md_pack2(base,frame,out,sizeof out,state,LZ4_compress_fast_extState);
    assert(n<500&&exo_cmd_get(out+4)==2);
    size_t pos=8;
    for(unsigned i=0;i<2;i++){
        uint32_t index=exo_cmd_get(out+pos),stored=exo_cmd_get(out+pos+4);
        pos+=8;assert(index==(i?899u:0u)&&stored<MD_BLOCK);
        assert(LZ4_decompress_safe((char*)out+pos,(char*)decoded,stored,MD_BLOCK)==MD_BLOCK);
        assert(!memcmp(decoded,frame+index*MD_BLOCK,MD_BLOCK));pos+=stored;
    }
    assert(pos==n);
    if(argc==2){FILE *f=fopen(argv[1],"wb");assert(f);assert(fwrite(out,1,n,f)==n);assert(!fclose(f));}
    printf("DLT2 two uniform blocks: %zu bytes (DLT1 8208)\n",n);
    uint32_t rng=12345;
    memset(frame,0,sizeof frame);
    for(size_t i=0;i<MD_BLOCK;i++){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;frame[i]=(uint8_t)rng;}
    n=md_pack2(base,frame,out,sizeof out,state,LZ4_compress_fast_extState);
    assert(n==8+8+MD_BLOCK&&exo_cmd_get(out+12)==MD_BLOCK&&!memcmp(out+16,frame,MD_BLOCK));
    assert(!md_pack2(base,frame,out,15,state,LZ4_compress_fast_extState));
    assert(!md_pack2(base,frame,out,sizeof out,NULL,LZ4_compress_fast_extState));
    for(size_t i=MD_BLOCK;i<MS_SIZE;i++){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;frame[i]=(uint8_t)rng;}
    assert(!md_pack2(base,frame,out,sizeof out,state,LZ4_compress_fast_extState));
    free(state);puts("DLT2 raw fallback/bounds PASS");
}
