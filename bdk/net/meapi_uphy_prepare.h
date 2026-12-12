/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_UPHY_PREPARE_H
#define EXO_MEAPI_UPHY_PREPARE_H
#include "meapi_pcie_supply.h"
#include "meapi_uphy_clock.h"
#include "meapi_pcie_power.h"
/* Read-only dependency evaluation for B01. No register writes or
 * authorization: even READY means only that these observations agree.
 * Independent electrical and recovery qualification is still required. */
enum up_prep_obstacle {
    UP_PREP_SD3_SELECTOR=1u, UP_PREP_SD3_POK=2u,
    UP_PREP_LDO1_SELECTOR=4u, UP_PREP_LDO1_MODE=8u,
    UP_PREP_LDO1_POK=16u, UP_PREP_CLOCK=32u,
    UP_PREP_SHARED_RESET=64u, UP_PREP_PRIVATE=128u,
    UP_PREP_LDO1_FPS=256u, UP_PREP_SD3_MODE=512u
};
struct up_prep_status {uint32_t obstacles;unsigned sd3_fps,ldo1_fps;};
static inline int up_prep_evaluate(const struct pr_snapshot *r,
    const struct pr_supply_evidence *s,const struct pr_fps_evidence *f,
    const struct ub_clock_evidence *c,struct up_prep_status *out)
{
    if(!r||!s||!f||!c||!out||r->chip!=2||(r->flags&~255u)||
       s->flags!=r->flags||f->flags!=r->flags||c->resource.chip!=2||
       c->resource.flags!=r->flags||c->raw==UINT32_MAX)return 0;
    struct up_prep_status v={0};
    v.sd3_fps=f->raw[PR_FPS_SD3]>>6;
    v.ldo1_fps=f->raw[PR_FPS_LDO1]>>6;
    if(s->raw[PR_SD3_VOLT]!=96)v.obstacles|=UP_PREP_SD3_SELECTOR;
    if(s->raw[PR_STATSD]&16)v.obstacles|=UP_PREP_SD3_POK;
    if(v.sd3_fps==3&&(s->raw[PR_SD3_CFG]&0x30)!=0x30)
        v.obstacles|=UP_PREP_SD3_MODE;
    if((s->raw[PR_LDO1_CFG]&63)!=8)v.obstacles|=UP_PREP_LDO1_SELECTOR;
    if(v.ldo1_fps!=3)v.obstacles|=UP_PREP_LDO1_FPS;
    else if((s->raw[PR_LDO1_CFG]&0xc0)!=0xc0)v.obstacles|=UP_PREP_LDO1_MODE;
    if(!(s->raw[PR_LDO1_CFG2]&8))v.obstacles|=UP_PREP_LDO1_POK;
    if(!ub_clock_gate_enabled(c->raw))v.obstacles|=UP_PREP_CLOCK;
    if(r->flags&(PR_PADCTL_RESET|PR_UPHY_RESET))v.obstacles|=UP_PREP_SHARED_RESET;
    if((r->flags&PR_POWER_PREPARED)!=PR_POWER_PREPARED)v.obstacles|=UP_PREP_PRIVATE;
    *out=v;return 1;
}
#endif
