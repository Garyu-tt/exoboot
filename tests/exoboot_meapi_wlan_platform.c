#include <assert.h>
#include <stdio.h>
#include "../bdk/net/meapi_wlan_platform.h"
int main(void)
{
    struct wp_state s;
    unsigned valid=0;
    for(unsigned e=0;e<1024;e++){
        assert(wp_init(&s,7));
        int expected=(e==WP_REQUIRED||e==(WP_REQUIRED|WP_POWER_STABLE)||
            e==(WP_REQUIRED|WP_POWER_STABLE|WP_CLOCK_STABLE)||
            e==(WP_REQUIRED|WP_POWER_STABLE|WP_CLOCK_STABLE|WP_PHY_READY)||
            e==WP_ALL);
        assert(wp_begin(&s,7,0,e)==expected);
        if(expected)valid++;
    }
    assert(valid==5);
    assert(wp_init(&s,7));
    assert(wp_begin(&s,7,0xffffff00u,WP_REQUIRED));
    assert(wp_observe(&s,7,0xffffff80u,WP_REQUIRED|WP_POWER_STABLE));
    assert(wp_observe(&s,7,0x100u,WP_ALL));
    assert(s.phase==WP_READY);
    assert(!wp_observe(&s,6,0x101u,WP_ALL));
    assert(s.phase==WP_READY);
    assert(wp_release(&s,7,0x200u));
    assert(wp_released(&s,7,0x201u,1,1));
    assert(s.epoch==8&&s.phase==WP_IDLE);
    assert(!wp_begin(&s,7,0x202u,WP_ALL));
    assert(wp_begin(&s,8,0x202u,WP_ALL));
    assert(!wp_observe(&s,8,0x203u,WP_ALL&~WP_USB_PRESERVED));
    assert(s.phase==WP_FAULT);
    assert(!wp_begin(&s,8,0x204u,WP_ALL));
    for(unsigned bit=1;bit<=WP_DMA_DISABLED;bit<<=1){
        assert(wp_init(&s,9)&&wp_begin(&s,9,0,WP_ALL));
        assert(!wp_observe(&s,9,1,WP_ALL&~bit));
        assert(s.phase==WP_FAULT);
    }
    assert(wp_init(&s,9)&&wp_begin(&s,9,0,WP_REQUIRED));
    wp_tick(&s,WP_QUALIFY_MS);assert(s.phase==WP_FAULT);
    assert(wp_init(&s,9)&&wp_begin(&s,9,0,WP_ALL));
    wp_tick(&s,WP_QUALIFY_MS);assert(s.phase==WP_FAULT);
    assert(wp_init(&s,9)&&wp_begin(&s,9,0,WP_ALL));
    assert(wp_release(&s,9,1));
    assert(!wp_released(&s,9,2,1,0)&&s.phase==WP_FAULT);
    assert(wp_init(&s,9)&&wp_begin(&s,9,0,WP_ALL));
    assert(wp_release(&s,9,1));
    wp_tick(&s,1+WP_RELEASE_MS);assert(s.phase==WP_FAULT);
    assert(wp_init(&s,UINT32_MAX-1));
    assert(!wp_begin(&s,UINT32_MAX-1,0,WP_ALL));
    puts("WLAN platform: 1024 evidence masks, loss, epoch, timeout, wrap and release PASS");
    return 0;
}
