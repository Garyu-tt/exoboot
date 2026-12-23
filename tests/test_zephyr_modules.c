/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../nyx/nyx_gui/frontend/registry/zephyr_modules.h"
int main(void)
{
    unsigned active=0,disabled=0,seen=0;
    assert(EXO_LEGACY_COUNT==12&&EXO_ROOT_COUNT==5);
    for(unsigned i=0;i<EXO_ZEPHYR_COUNT;++i){
        const struct exo_zephyr_module *m=exo_zephyr_module_for(i);
        assert(m&&m->id==i&&m->key&&*m->key&&m->title&&*m->title&&
               m->description&&*m->description);
        for(unsigned j=0;j<i;++j)
            assert(strcmp(m->key,exo_zephyr_module_for(j)->key));
        unsigned route=exo_zephyr_route_for(i);
        if(m->access==EXO_ZEPHYR_UNAVAILABLE){
            assert(route==EXO_PAGE_COUNT&&m->route==EXO_PAGE_COUNT);++disabled;
        }else{
            assert(route<EXO_LEGACY_COUNT&&!(seen&(1u<<route)));
            assert(exo_root_for_page(route)>=EXO_ROOT_BOOT);
            seen|=1u<<route;++active;
        }
    }
    assert(active==7&&disabled==5);
    assert(exo_zephyr_route_for(EXO_ZEPHYR_MEDIA)==EXO_PAGE_VIRTUAL);
    assert(exo_zephyr_route_for(EXO_ZEPHYR_MEAPI)==EXO_PAGE_MANAGEMENT);
    assert(exo_zephyr_route_for(EXO_ZEPHYR_ASMODEUS)==EXO_PAGE_COUNT);
    assert(!exo_zephyr_module_for(EXO_ZEPHYR_COUNT));
    assert(exo_zephyr_route_for(~0u)==EXO_PAGE_COUNT);
    assert(exo_zephyr_content_height()==854);
    puts("ZEPHYR registry: PASS");return 0;
}
