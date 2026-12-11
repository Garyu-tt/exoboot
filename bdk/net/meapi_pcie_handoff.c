/* SPDX-License-Identifier: GPL-2.0-only */
#include <soc/clock.h>
#include <soc/t210.h>
#include "meapi_pcie_handoff.h"

static int reference(const struct pr_power_evidence *e)
{
    return e->decoded==1&&e->plle_enabled==1&&e->plle_locked==1&&
        e->plle_sequence==!!(e->plle_aux&BIT(24))&&
        e->plle_base!=UINT32_MAX&&e->plle_misc!=UINT32_MAX&&
        e->plle_aux!=UINT32_MAX&&e->clamp_raw!=UINT32_MAX&&
        (e->plle_base&BIT(31))&&(e->plle_misc&BIT(11));
}
enum pr_handoff_result pr_handoff_plan(const struct pr_snapshot *s,
    const struct pr_power_evidence *e,const struct pr_handoff_proof *p,
    struct pr_handoff_command *out)
{
    if(!s||!e||!p||!out||s->chip!=GP_HIDREV_MAJOR_T210||
       e->chip!=s->chip||e->flags!=s->flags)
        return PR_HANDOFF_INVALID;
    if(s->flags!=PR_POWER_PREPARED)return PR_HANDOFF_STATE;
    if(p->isolation_released!=1)return PR_HANDOFF_ISOLATION;
    if(!reference(e)||p->reference_delivered!=1)return PR_HANDOFF_REFERENCE;
    if(p->exclusive!=1||p->recovery!=1)return PR_HANDOFF_PROOF;
    *out=(struct pr_handoff_command){BIT(CLK_U_AFI),*s,
        {s->chip,s->flags&~PR_AFI_RESET}};
    return PR_HANDOFF_READY;
}
int pr_handoff_confirm(const struct pr_handoff_command *c,
    const struct pr_power_evidence *before,const struct pr_power_evidence *after)
{
    if(!c||!before||!after||c->reset_mask!=BIT(CLK_U_AFI)||
       c->before.chip!=GP_HIDREV_MAJOR_T210||
       c->after.chip!=c->before.chip||c->before.flags!=PR_POWER_PREPARED||
       c->after.flags!=(PR_POWER_PREPARED&~PR_AFI_RESET)||
       before->chip!=c->before.chip||after->chip!=c->after.chip||
       before->flags!=c->before.flags||after->flags!=c->after.flags||
       !reference(before)||!reference(after))return 0;
    return before->clamp_raw==after->clamp_raw&&
        before->plle_base==after->plle_base&&before->plle_misc==after->plle_misc&&
        before->plle_aux==after->plle_aux;
}
