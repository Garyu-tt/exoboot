/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/zephyr_compose.h"
int main(void)
{
    unsigned char guest[80],saved[80],overlay[32],out[88],before[88];
    memset(guest,20,sizeof guest);memcpy(saved,guest,sizeof guest);
    memset(overlay,0,sizeof overlay);
    struct exo_zr r;
    assert(!exo_zr_init(&r,EXO_ZCTX_GUEST,9,2));
    struct exo_zcomp_view g={guest,sizeof guest,40,9,2};
    struct exo_zcomp_view o={overlay,sizeof overlay,16,3,2};
    memset(out,0xa5,sizeof out);
    assert(!exo_zcomp_frame(&r,&g,NULL,out,sizeof out,44));
    for(unsigned y=0;y<2;++y){
        assert(!memcmp(out+y*44,guest+y*40,36));
        for(unsigned i=36;i<44;++i)assert(out[y*44+i]==0xa5);
    }
    assert(!exo_zr_chord(&r,1,0,0));
    assert(exo_zr_chord(&r,1,1,1)&EXO_ZR_SHOW);
    for(unsigned y=0;y<2;++y){
        unsigned char *p=overlay+y*16;
        for(unsigned x=0;x<3;++x){p[x*4]=220;p[x*4+1]=120;p[x*4+2]=60;}
        p[3]=0;p[7]=128;p[11]=255;
    }
    assert(!exo_zcomp_frame(&r,&g,&o,out,sizeof out,44));
    for(unsigned y=0;y<2;++y){
        unsigned char *p=out+y*44;
        assert(!memcmp(p,guest+y*40,28));
        assert(p[28]==120&&p[29]==70&&p[30]==40&&p[31]==20);
        assert(p[32]==220&&p[33]==120&&p[34]==60&&p[35]==20);
        assert(p[36]==0xa5);
    }
    assert(!memcmp(guest,saved,sizeof guest));
    memcpy(before,out,sizeof out);
    assert(exo_zcomp_frame(&r,&g,&o,out,79,44)==-1);
    assert(!memcmp(out,before,sizeof out));
    assert(exo_zcomp_frame(&r,&g,&o,guest,sizeof guest,40)==-1);
    assert(!memcmp(guest,saved,sizeof guest));
    o.width=2;assert(exo_zcomp_frame(&r,&g,&o,out,sizeof out,44)==-1);
    o.width=3;o.pixels=out;
    assert(exo_zcomp_frame(&r,&g,&o,out,sizeof out,44)==-1);
    assert(!memcmp(out,before,sizeof out));
    assert(exo_zr_chord(&r,1,0,0)&EXO_ZR_CONSUME_CHORD);
    assert(exo_zr_chord(&r,1,1,1)&EXO_ZR_HIDE);
    memset(guest,99,sizeof guest);
    assert(!exo_zcomp_frame(&r,&g,NULL,out,sizeof out,44));
    for(unsigned y=0;y<2;++y)assert(!memcmp(out+y*44,guest+y*40,36));
    puts("ZEPHYR separate-output compositor: PASS");return 0;
}
