/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/zephyr_runtime.h"
int main(void)
{
    struct exo_zr r;
    assert(exo_zr_init(&r,EXO_ZCTX_PREBOOT,1280,720)==-1);
    assert(!exo_zr_chord(&r,1,1,1));
    for(unsigned context=EXO_ZCTX_GUEST;context<=EXO_ZCTX_NATIVE_OS;++context){
        assert(!exo_zr_init(&r,(enum exo_zcap_context)context,1280,720));
        assert(r.rect.x==854&&r.rect.width==426&&r.rect.height==720);
        assert(!r.registry.count&&!r.visible);
        assert(!exo_zr_chord(&r,1,1,1));
        assert(!exo_zr_chord(&r,1,0,0));
        assert(!exo_zr_chord(&r,1,1,0));
        assert(exo_zr_chord(&r,1,1,1)==(EXO_ZR_CONSUME_CHORD|EXO_ZR_SHOW));
        for(unsigned i=0;i<500;++i)assert(exo_zr_chord(&r,1,1,1)==EXO_ZR_CONSUME_CHORD);
        assert(r.visible);
        assert(exo_zr_chord(&r,1,0,1)==EXO_ZR_CONSUME_CHORD);
        assert(exo_zr_chord(&r,1,0,0)==EXO_ZR_CONSUME_CHORD);
        assert(!exo_zr_chord(&r,1,0,1));
        assert(exo_zr_chord(&r,1,1,1)==(EXO_ZR_CONSUME_CHORD|EXO_ZR_HIDE));
        assert(!r.visible);
        assert(exo_zr_chord(&r,1,0,0)==EXO_ZR_CONSUME_CHORD);
        assert(exo_zr_chord(&r,1,1,1)==(EXO_ZR_CONSUME_CHORD|EXO_ZR_SHOW));
        assert(exo_zr_chord(&r,0,0,0)==EXO_ZR_HIDE&&!r.visible);
        assert(!exo_zr_chord(&r,1,1,1));
        assert(!exo_zr_chord(&r,1,0,0));
        assert(exo_zr_chord(&r,1,1,1)&EXO_ZR_SHOW);
        assert(exo_zr_stop(&r)==EXO_ZR_HIDE&&!r.enabled);
    }
    puts("ZEPHYR runtime-only lifecycle: PASS");return 0;
}
