/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/registry/zephyr_native_caps.h"
int main(void)
{
    struct exo_zcap_registry r={0};
    assert(exo_zcap_get(&r,0)==EXO_ZCAP_UNKNOWN);
    assert(exo_zephyr_native_route(&r,0)==EXO_PAGE_COUNT);
    assert(!exo_zephyr_native_snapshot(&r));
    unsigned active=0;
    for(unsigned i=0;i<EXO_ZEPHYR_COUNT;++i){
        assert(exo_zephyr_primary_cap(i)<EXO_ZCAP_COUNT);
        if(exo_zephyr_native_route(&r,i)<EXO_LEGACY_COUNT)++active;
    }
    assert(active==7);
    assert(exo_zcap_get(&r,EXO_ZCAP_MEDIA_HOTPLUG)==EXO_ZCAP_UNAVAILABLE);
    assert(exo_zcap_get(&r,EXO_ZCAP_WIFI_LINK)==EXO_ZCAP_UNAVAILABLE);
    assert(exo_zcap_publish(&r,EXO_ZCAP_MEDIA_INSPECT,EXO_ZOWNER_MEAPI,1,2,EXO_ZCAP_READY)==-1);
    assert(exo_zcap_publish(&r,EXO_ZCAP_MEDIA_INSPECT,EXO_ZOWNER_MEDIA,1,1,EXO_ZCAP_BUSY)==-1);
    assert(!exo_zcap_publish(&r,EXO_ZCAP_MEDIA_INSPECT,EXO_ZOWNER_MEDIA,1,2,EXO_ZCAP_BUSY));
    assert(exo_zephyr_native_route(&r,EXO_ZEPHYR_MEDIA)==EXO_PAGE_COUNT);
    assert(!exo_zcap_publish(&r,EXO_ZCAP_MEDIA_INSPECT,EXO_ZOWNER_MEDIA,1,3,EXO_ZCAP_MENU_ONLY));
    assert(exo_zephyr_native_route(&r,EXO_ZEPHYR_MEDIA)==EXO_PAGE_VIRTUAL);
    assert(!exo_zcap_transition(&r,EXO_ZCTX_GUEST)&&r.epoch==2);
    for(unsigned i=0;i<EXO_ZCAP_COUNT;++i)assert(exo_zcap_get(&r,i)==EXO_ZCAP_UNKNOWN);
    assert(exo_zcap_publish(&r,EXO_ZCAP_MEDIA_HOTPLUG,EXO_ZOWNER_MEDIA,1,4,EXO_ZCAP_READY)==-1);
    assert(!exo_zcap_publish(&r,EXO_ZCAP_MEDIA_HOTPLUG,EXO_ZOWNER_MEDIA,2,1,EXO_ZCAP_READY));
    assert(exo_zephyr_native_route(&r,EXO_ZEPHYR_MEDIA)==EXO_PAGE_COUNT);
    assert(exo_zcap_publish(&r,EXO_ZCAP_COUNT,EXO_ZOWNER_MEDIA,2,2,EXO_ZCAP_READY)==-1);
    assert(exo_zcap_publish(&r,EXO_ZCAP_MEDIA_HOTPLUG,EXO_ZOWNER_MEDIA,2,2,(enum exo_zcap_state)99)==-1);
    r.epoch=UINT32_MAX;assert(exo_zcap_transition(&r,EXO_ZCTX_NATIVE_OS)==-1);
    puts("ZEPHYR capability contract: PASS");return 0;
}
