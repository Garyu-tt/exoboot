/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEDIA_HOTKEY_H
#define EXO_MEDIA_HOTKEY_H
struct exo_media_hotkey { unsigned armed, capture, chord; };
enum { EXO_HOTKEY_CONSUME=1, EXO_HOTKEY_SCREENSHOT=2, EXO_HOTKEY_MEDIA=4 };
/* Physical input only. Capture alone fires on release so either button
 * order can enter the chord without an accidental screenshot. Reconnect
 * requires a neutral sample. A chord is consumed until both are released. */
static inline unsigned exo_media_hotkey_step(struct exo_media_hotkey *s,
                                             int valid, int home, int cap)
{
    if(!valid){*s=(struct exo_media_hotkey){0};return 0;}
    if(!s->armed){
        if(!home&&!cap)s->armed=1;
        return cap?EXO_HOTKEY_CONSUME:0;
    }
    if(s->chord){
        if(!home&&!cap){s->chord=0;s->capture=0;}
        return EXO_HOTKEY_CONSUME;
    }
    if(home&&cap){
        s->chord=1;s->capture=0;
        return EXO_HOTKEY_CONSUME|EXO_HOTKEY_MEDIA;
    }
    if(cap){s->capture=1;return EXO_HOTKEY_CONSUME;}
    if(s->capture){s->capture=0;return EXO_HOTKEY_CONSUME|EXO_HOTKEY_SCREENSHOT;}
    return 0;
}
#endif
