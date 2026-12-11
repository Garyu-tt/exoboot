#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include "../exoboot/remote/meapi_watchdog.h"
static unsigned arms,stops;
static void arm(void){++arms;}
static void disarm(void){++stops;}
int main(void){
    struct mw_guard g={0};
    const struct mw_ops ops={arm,disarm};
    assert(!mw_request_trial(&g,false));
    assert(!mw_begin(&g,MW_NONE,0,&ops));
    assert(mw_begin(&g,MW_ENUM,100,&ops));
    assert(!mw_begin(&g,MW_BULK,101,&ops));
    assert(!mw_request_trial(&g,true));
    assert(!mw_end(&g,MW_BULK,102,&ops));
    assert(mw_end(&g,MW_ENUM,103,&ops));
    assert(g.completed==1&&g.max_ms==3&&!g.overruns&&!arms&&!stops);
    assert(!mw_end(&g,MW_ENUM,104,&ops));
    assert(mw_request_trial(&g,true));
    assert(!mw_request_trial(&g,true));
    assert(mw_begin(&g,MW_BULK,0xffffff00u,&ops));
    assert(g.armed&&!g.trial&&arms==1);
    assert(mw_end(&g,MW_BULK,0x100u,&ops));
    assert(!g.armed&&stops==1&&g.max_ms==512);
    assert(mw_begin(&g,MW_ENUM,1000,&ops));
    assert(mw_end(&g,MW_ENUM,5999,&ops));
    assert(g.overruns==0&&arms==1&&stops==1);
    assert(mw_begin(&g,MW_BULK,1000,&ops));
    assert(mw_end(&g,MW_BULK,6000,&ops));
    assert(g.overruns==1&&g.max_ms==5000);
    assert(mw_request_trial(&g,true));
    assert(mw_begin(&g,MW_ENUM,0,NULL));
    assert(!g.armed&&!g.trial&&arms==1);
    assert(mw_end(&g,MW_ENUM,1,NULL));
    g.completed=g.overruns=UINT32_MAX;
    assert(mw_begin(&g,MW_BULK,0,&ops));
    assert(mw_end(&g,MW_BULK,6000,&ops));
    assert(g.completed==UINT32_MAX&&g.overruns==UINT32_MAX&&g.max_ms==6000);
    puts("MEAPI watchdog: scope, one-shot, wraparound, threshold and saturation PASS");
    return 0;
}
