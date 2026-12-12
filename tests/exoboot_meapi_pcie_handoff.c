/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bdk/net/meapi_pcie_handoff.h"
static struct pr_power_evidence evidence(unsigned chip,unsigned flags,unsigned bits)
{
    return (struct pr_power_evidence){.chip=chip,.flags=flags,
        .clamp_raw=(bits&4)?8:0,.plle_base=(bits&1)?1u<<31:0,
        .plle_misc=(bits&2)?1u<<11:0,.plle_aux=(bits&8)?1u<<24:0,
        .plle_enabled=!!(bits&1),.plle_locked=!!(bits&2),
        .clamp_bit=!!(bits&4),.plle_sequence=!!(bits&8),.decoded=chip==1};
}
int main(void)
{
    unsigned cases=0,accepted=0,transitions=0;
    for(unsigned chip=0;chip<4;chip++)
    for(unsigned flags=0;flags<256;flags++)
    for(unsigned bits=0;bits<16;bits++)
    for(unsigned proof=0;proof<16;proof++){
        struct pr_snapshot s={chip,flags};
        struct pr_power_evidence e=evidence(chip,flags,bits);
        struct pr_handoff_proof p={proof&1,(proof>>1)&1,(proof>>2)&1,(proof>>3)&1};
        struct pr_handoff_command c={.reset_mask=99,.before={99,99},.after={99,99}};
        int ok=chip==1&&flags==PR_POWER_PREPARED&&(bits&3)==3&&proof==15;
        assert((pr_handoff_plan(&s,&e,&p,&c)==PR_HANDOFF_READY)==ok);
        if(ok){
            accepted++;
            assert(c.reset_mask==256&&c.before.flags==63&&c.after.flags==47);
            for(unsigned f=0;f<256;f++)
            for(unsigned v=0;v<16;v++){
                struct pr_power_evidence a=evidence(chip,f,v);
                assert(pr_handoff_confirm(&c,&e,&a)==(f==47&&v==bits));
                transitions++;
            }
        }else assert(c.reset_mask==99&&c.before.chip==99&&c.after.chip==99);
        cases++;
    }
    struct pr_snapshot s={1,63};
    struct pr_power_evidence e=evidence(1,63,3),a=evidence(1,47,3);
    struct pr_handoff_proof p={1,1,1,1};
    struct pr_handoff_command c;
    assert(pr_handoff_plan(&s,&e,&p,&c)==PR_HANDOFF_READY);
    assert(pr_handoff_confirm(&c,&e,&a));
    a.plle_aux|=1u<<6;assert(!pr_handoff_confirm(&c,&e,&a));
    a=evidence(1,47,3);a.clamp_raw=UINT32_MAX;assert(!pr_handoff_confirm(&c,&e,&a));
    a=evidence(1,47,3);a.plle_base=0;assert(!pr_handoff_confirm(&c,&e,&a));
    a=evidence(1,47,3);a.plle_misc=0;assert(!pr_handoff_confirm(&c,&e,&a));
    a=evidence(1,47,3);a.plle_sequence=1;assert(!pr_handoff_confirm(&c,&e,&a));
    a=evidence(1,47,3);c.reset_mask|=64;assert(!pr_handoff_confirm(&c,&e,&a));
    assert(pr_handoff_plan(0,&e,&p,&c)==PR_HANDOFF_INVALID);
    assert(pr_handoff_plan(&s,&e,&p,0)==PR_HANDOFF_INVALID);
    assert(!pr_handoff_confirm(0,&e,&a));
    printf("PCIe handoff: %u plans (%u accepted), %u transitions PASS\n",cases,accepted,transitions);
}
