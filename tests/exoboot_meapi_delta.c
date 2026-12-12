#include <assert.h>
#include <stdio.h>
#include "../exoboot/remote/meapi_delta.h"
static uint8_t base[MS_SIZE],frame[MS_SIZE],out[MS_SIZE];
int main(void){
    size_t n=md_pack(base,frame,out,sizeof out);
    assert(n==8&&exo_cmd_get(out)==MD_MAGIC&&!exo_cmd_get(out+4));
    frame[0]=1;frame[MS_SIZE-1]=2;
    n=md_pack(base,frame,out,sizeof out);
    assert(n==8+2*(4+MD_BLOCK)&&exo_cmd_get(out+4)==2);
    assert(exo_cmd_get(out+8)==0&&out[12]==1);
    assert(exo_cmd_get(out+12+MD_BLOCK)==MS_SIZE/MD_BLOCK-1&&out[n-1]==2);
    assert(!md_pack(base,frame,out,8));
    memset(frame,3,sizeof frame);assert(!md_pack(base,frame,out,sizeof out));
    assert(!md_pack(NULL,frame,out,sizeof out));
    puts("MEAPI delta: unchanged=8 bytes, two blocks=8208 bytes; dense fallback PASS");
}
