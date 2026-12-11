#include <assert.h>
#include <stdio.h>
#include "../exoboot/remote/meapi_resident.h"
static unsigned cases;
static void matrix(void){
    for(unsigned g=0;g<=MR_WINDOWS;g++)
    for(unsigned p=0;p<=MR_EXTERNAL;p++)
    for(unsigned mask=0;mask<=MR_ALL;mask++)
    for(unsigned e=0;e<=MR_EVIDENCE_ALL;e++){
        struct mr_plan plan={g,p,mask};
        int expect;
        if(g==MR_PREBOOT)expect=p==MR_LOCAL;
        else if(p==MR_LOCAL)expect=mask==0;
        else{
            expect=mask!=0;
            if(p==MR_COOPERATIVE)expect=expect&&g!=MR_HORIZON&&(e&31u)==31u;
            else expect=expect&&(e&32u);
            if(mask&1u)expect=expect&&(e&64u);
            if(mask&2u)expect=expect&&(e&128u);
        }
        assert(mr_plan_valid(plan,e)==!!expect);
        cases++;
    }
}
int main(void){
    matrix();
    struct mr_state s;
    struct mr_plan stock={MR_HORIZON,MR_LOCAL,0};
    struct mr_plan linux={MR_LINUX,MR_COOPERATIVE,MR_WLAN};
    assert(!mr_init(&s,0,MR_ALL));assert(!mr_init(&s,1,4));
    assert(mr_init(&s,42,MR_ALL));
    assert(mr_available(&s,42)==MR_ALL);
    assert(!mr_prepare(&s,41,stock,0));
    assert(!mr_prepare(&s,42,linux,0));
    assert(mr_prepare(&s,42,linux,MR_EVIDENCE_ALL));
    assert(!mr_available(&s,42));
    assert(!mr_commit(&s,42,MR_EVIDENCE_ALL));
    assert(!mr_quiesced(&s,42,MR_USB,0));
    assert(!mr_quiesced(&s,42,MR_ALL,MR_ALL));
    assert(mr_quiesced(&s,42,MR_USB,MR_USB));
    assert(!mr_commit(&s,42,0));
    assert(mr_commit(&s,42,MR_EVIDENCE_ALL));
    assert(s.epoch==43&&s.guest==MR_LINUX);
    assert(!mr_available(&s,42)&&mr_available(&s,43)==MR_WLAN);
    assert(!mr_prepare(&s,43,(struct mr_plan){MR_WINDOWS,MR_COOPERATIVE,MR_USB},MR_EVIDENCE_ALL));
    assert(mr_prepare(&s,43,stock,0));
    assert(mr_abort(&s,43,1));
    assert(s.epoch==44&&s.guest==MR_LINUX&&mr_available(&s,44)==MR_WLAN);
    assert(mr_prepare(&s,44,stock,0));
    assert(mr_quiesced(&s,44,MR_WLAN,MR_WLAN));
    assert(mr_abort(&s,44,1));
    assert(s.phase==MR_FAULT&&!mr_available(&s,45));
    assert(!mr_prepare(&s,45,stock,0));
    assert(mr_init(&s,10,MR_ALL));
    assert(mr_prepare(&s,10,stock,0));
    assert(mr_quiesced(&s,10,MR_ALL,MR_ALL));
    assert(mr_commit(&s,10,0));assert(s.epoch==11&&!mr_available(&s,11));
    assert(mr_init(&s,UINT32_MAX-1,MR_ALL));
    assert(!mr_prepare(&s,s.epoch,stock,0));
    printf("MEAPI resident: %u policy combinations + lifecycle PASS\n",cases);
    return 0;
}
