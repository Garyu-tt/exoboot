/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/widgets/media_hotkey.h"
int main(void)
{
    struct exo_media_hotkey s={0};
    const unsigned c=EXO_HOTKEY_CONSUME,m=EXO_HOTKEY_MEDIA,p=EXO_HOTKEY_SCREENSHOT;
    assert(exo_media_hotkey_step(&s,1,1,1)==c);
    assert(!exo_media_hotkey_step(&s,1,0,0));
    assert(exo_media_hotkey_step(&s,1,0,1)==c);
    assert(exo_media_hotkey_step(&s,1,0,1)==c);
    assert(exo_media_hotkey_step(&s,1,0,0)==(c|p));
    assert(!exo_media_hotkey_step(&s,1,0,0));
    for(unsigned order=0;order<2;order++){
        assert(exo_media_hotkey_step(&s,1,order,!order)==(order?0:c));
        assert(exo_media_hotkey_step(&s,1,1,1)==(c|m));
        for(unsigned hold=0;hold<500;hold++)
            assert(exo_media_hotkey_step(&s,1,1,1)==c);
        assert(exo_media_hotkey_step(&s,1,!order,order)==c);
        assert(exo_media_hotkey_step(&s,1,1,1)==c);
        assert(exo_media_hotkey_step(&s,1,0,0)==c);
        assert(!exo_media_hotkey_step(&s,1,0,0));
    }
    assert(exo_media_hotkey_step(&s,1,0,1)==c);
    assert(!exo_media_hotkey_step(&s,0,0,0));
    assert(exo_media_hotkey_step(&s,1,0,1)==c);
    assert(!exo_media_hotkey_step(&s,1,0,0));
    assert(exo_media_hotkey_step(&s,1,1,1)==(c|m));
    assert(!exo_media_hotkey_step(&s,0,0,0));
    assert(exo_media_hotkey_step(&s,1,1,1)==c);
    puts("Media hotkey: PASS");
    return 0;
}
