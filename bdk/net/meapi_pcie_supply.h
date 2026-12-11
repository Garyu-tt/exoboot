/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_PCIE_SUPPLY_H
#define EXO_MEAPI_PCIE_SUPPLY_H
#include "meapi_pcie_resource.h"
/* Read-only B01 supply evidence. No voltage or enable commands. */
enum pr_supply_reg { PR_SD3_VOLT, PR_SD3_CFG, PR_STATSD,
    PR_LDO1_CFG, PR_LDO1_CFG2, PR_SUPPLY_COUNT };
typedef int (*pr_supply_read)(void *,enum pr_supply_reg,uint8_t *);
typedef int (*pr_supply_snapshot)(void *,struct pr_snapshot *);
struct pr_supply_evidence { uint32_t flags; uint8_t raw[PR_SUPPLY_COUNT]; };
static inline int pr_supply_capture(pr_supply_snapshot snap,pr_supply_read read,
    void *ctx,struct pr_supply_evidence *out)
{
    struct pr_snapshot a,b;
    struct pr_supply_evidence e;
    if(!snap||!read||!out||!snap(ctx,&a)||a.chip!=2||(a.flags&~255u))return 0;
    e.flags=a.flags;
    for(unsigned i=0;i<PR_SUPPLY_COUNT;i++)
        if(!read(ctx,(enum pr_supply_reg)i,&e.raw[i]))return 0;
    if(!snap(ctx,&b)||a.chip!=b.chip||a.flags!=b.flags)return 0;
    for(unsigned i=0;i<PR_SUPPLY_COUNT;i++){
        uint8_t v;
        if(!read(ctx,(enum pr_supply_reg)i,&v)||v!=e.raw[i])return 0;
    }
    if(!snap(ctx,&b)||a.chip!=b.chip||a.flags!=b.flags)return 0;
    *out=e;return 1;
}
#endif
