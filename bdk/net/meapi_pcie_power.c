/* SPDX-License-Identifier: GPL-2.0-only */
#include <soc/t210.h>
#include "meapi_pcie_power.h"

static const uint32_t masks[]={PR_POWER_ON,PR_AFI_CLOCK,PR_PCIE_CLOCK};
static const enum pr_power_action forward[]={PR_POWER_GATE_ON,PR_POWER_AFI_ON,PR_POWER_PEX_ON};
static const enum pr_power_action reverse[]={PR_POWER_GATE_OFF,PR_POWER_AFI_OFF,PR_POWER_PEX_OFF};
static int same(const struct pr_snapshot *a,const struct pr_snapshot *b)
{
    return a->chip==b->chip&&a->flags==b->flags;
}
int pr_power_is_cold(const struct pr_snapshot *v)
{
    return v&&(v->chip==GP_HIDREV_MAJOR_T210||v->chip==GP_HIDREV_MAJOR_T210B01)&&
        v->flags==PR_POWER_COLD;
}
static int valid_ops(const struct pr_power_ops *o,unsigned polls)
{
    return o&&o->snapshot&&o->apply&&o->wait&&polls&&polls<=PR_POWER_MAX_POLLS;
}
static int same_provider(const struct pr_power_session *s,
    const struct pr_power_ops *o,void *ctx)
{
    return s->owner==o&&s->context==ctx&&
        s->bound.snapshot==o->snapshot&&s->bound.apply==o->apply&&
        s->bound.wait==o->wait;
}
static enum pr_power_result uncertain(struct pr_power_session *s)
{
    s->uncertain=1;
    return PR_POWER_UNCERTAIN;
}
/* A transition is accepted only on the exact expected readback.
 * Do not retry or compensate for a command with unknown outcome. */
static enum pr_power_ack step(const struct pr_power_ops *o,void *ctx,
    unsigned polls,struct pr_power_session *s,enum pr_power_action action,
    uint32_t next)
{
    struct pr_snapshot v,expected={s->last.chip,next};
    if(!o->snapshot(ctx,&v)||!same(&v,&s->last))return PR_POWER_UNKNOWN;
    enum pr_power_ack ack=o->apply(ctx,action);
    if(ack==PR_POWER_REJECTED){
        if(!o->snapshot(ctx,&v)||!same(&v,&s->last))return PR_POWER_UNKNOWN;
        return ack;
    }
    if(ack!=PR_POWER_APPLIED)return PR_POWER_UNKNOWN;
    for(unsigned i=0;i<polls;i++){
        if(!o->snapshot(ctx,&v))return PR_POWER_UNKNOWN;
        if(same(&v,&expected)){s->last=v;return PR_POWER_APPLIED;}
        if(!same(&v,&s->last))return PR_POWER_UNKNOWN;
        if(i+1<polls)o->wait(ctx);
    }
    return PR_POWER_UNKNOWN;
}
static enum pr_power_result restore(const struct pr_power_ops *o,void *ctx,
    unsigned polls,struct pr_power_session *s)
{
    for(unsigned i=3;i>0;i--){
        uint32_t mask=masks[i-1];
        if(!(s->last.flags&mask))continue;
        if(step(o,ctx,polls,s,reverse[i-1],s->last.flags&~mask)!=PR_POWER_APPLIED)
            return uncertain(s);
    }
    struct pr_snapshot v;
    if(!o->snapshot(ctx,&v)||!same(&v,&s->initial))return uncertain(s);
    *s=(struct pr_power_session){0};
    return PR_POWER_RESTORED;
}
enum pr_power_result pr_power_prepare(const struct pr_power_ops *o,void *ctx,
    const struct pr_power_proof *p,unsigned polls,struct pr_power_session *s)
{
    if(!valid_ops(o,polls)||!p||!s||s->active||s->uncertain||
       p->exclusive!=1||p->board!=1||p->supplies!=1||p->recovery!=1||
       p->shared_untouched!=1)return PR_POWER_DENIED;
    struct pr_snapshot v;
    if(!o->snapshot(ctx,&v)||!pr_power_is_cold(&v))return PR_POWER_DENIED;
    *s=(struct pr_power_session){.initial=v,.last=v,.active=1,
        .owner=o,.bound=*o,.context=ctx};
    for(unsigned i=0;i<3;i++){
        enum pr_power_ack ack=step(o,ctx,polls,s,forward[i],s->last.flags|masks[i]);
        if(ack==PR_POWER_UNKNOWN)return uncertain(s);
        if(ack==PR_POWER_REJECTED)return restore(o,ctx,polls,s);
    }
    return PR_POWER_OK;
}
enum pr_power_result pr_power_release(const struct pr_power_ops *o,void *ctx,
    unsigned polls,struct pr_power_session *s)
{
    if(!valid_ops(o,polls)||!s||!s->active||s->uncertain)return PR_POWER_DENIED;
    /* A wrong provider must not even observe or touch either domain.
     * Preserve the legitimate owner's ability to release later. */
    if(!same_provider(s,o,ctx))return PR_POWER_DENIED;
    if(s->initial.flags!=PR_POWER_COLD||s->last.flags!=PR_POWER_PREPARED||
       s->initial.chip!=s->last.chip)return uncertain(s);
    return restore(o,ctx,polls,s);
}
