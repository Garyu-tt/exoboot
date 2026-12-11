/* SPDX-License-Identifier: GPL-2.0-only */
#include "meapi_wlan_platform.h"

static int coherent(uint32_t e)
{
    if((e&~WP_ALL)||(e&WP_REQUIRED)!=WP_REQUIRED)return 0;
    if((e&WP_CLOCK_STABLE)&&!(e&WP_POWER_STABLE))return 0;
    if((e&WP_PHY_READY)&&!(e&WP_CLOCK_STABLE))return 0;
    if((e&WP_LINK_READY)&&!(e&WP_PHY_READY))return 0;
    return 1;
}
static void fault(struct wp_state *s)
{
    s->phase=WP_FAULT;s->evidence=0;
}
int wp_init(struct wp_state *s,uint32_t epoch)
{
    if(!s||!epoch||epoch==UINT32_MAX)return 0;
    *s=(struct wp_state){.epoch=epoch,.phase=WP_IDLE};
    return 1;
}
int wp_begin(struct wp_state *s,uint32_t epoch,uint32_t now,uint32_t e)
{
    if(!s||s->epoch!=epoch||s->phase!=WP_IDLE||epoch>=UINT32_MAX-1||
       !coherent(e))return 0;
    s->started=s->last_seen=now;s->evidence=e;s->phase=WP_QUALIFYING;
    if(e==WP_ALL)s->phase=WP_READY;
    return 1;
}
void wp_tick(struct wp_state *s,uint32_t now)
{
    if(!s)return;
    if((s->phase==WP_QUALIFYING&&(uint32_t)(now-s->started)>=WP_QUALIFY_MS)||
       (s->phase==WP_READY&&(uint32_t)(now-s->last_seen)>=WP_QUALIFY_MS)||
       (s->phase==WP_RELEASING&&(uint32_t)(now-s->started)>=WP_RELEASE_MS))
        fault(s);
}
int wp_observe(struct wp_state *s,uint32_t epoch,uint32_t now,uint32_t e)
{
    if(!s||s->epoch!=epoch)return 0;
    wp_tick(s,now);
    if(s->phase!=WP_QUALIFYING&&s->phase!=WP_READY)return 0;
    /* Loss of any previously observed requirement is terminal. */
    if(!coherent(e)||(e&s->evidence)!=s->evidence){fault(s);return 0;}
    s->evidence=e;s->last_seen=now;
    if(e==WP_ALL)s->phase=WP_READY;
    return 1;
}
int wp_release(struct wp_state *s,uint32_t epoch,uint32_t now)
{
    if(!s||s->epoch!=epoch)return 0;
    wp_tick(s,now);
    if(s->phase!=WP_READY&&s->phase!=WP_QUALIFYING)return 0;
    s->phase=WP_RELEASING;s->started=now;s->evidence=0;
    return 1;
}
int wp_released(struct wp_state *s,uint32_t epoch,uint32_t now,int restored,int drained)
{
    if(!s||s->epoch!=epoch)return 0;
    wp_tick(s,now);
    if(s->phase!=WP_RELEASING)return 0;
    if(restored!=1||drained!=1){fault(s);return 0;}
    ++s->epoch;s->phase=WP_IDLE;s->evidence=0;
    return 1;
}
