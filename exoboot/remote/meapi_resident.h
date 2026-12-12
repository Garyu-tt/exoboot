/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MEAPI_RESIDENT_H
#define MEAPI_RESIDENT_H
#include <stdint.h>

/* Supervisor-side policy only. Serialize calls externally. Evidence is
 * supplied by a trusted platform backend, not by a guest or remote client.
 * No MMIO, physical addresses, boot patches, DMA or reset side effects. */
enum mr_guest { MR_PREBOOT, MR_HORIZON, MR_LINUX, MR_WINDOWS };
enum mr_placement { MR_LOCAL, MR_COOPERATIVE, MR_EXTERNAL };
enum mr_phase { MR_RUNNING, MR_QUIESCING, MR_READY, MR_FAULT };
enum mr_resource { MR_USB=1u, MR_WLAN=2u };
#define MR_ALL (MR_USB|MR_WLAN)
enum mr_evidence {
    MR_MEMORY_ISOLATED=1u, MR_DMA_ISOLATED=2u, MR_SCHEDULER_QUALIFIED=4u,
    MR_POWER_THERMAL_PRESERVED=8u, MR_GUEST_COOPERATES=16u,
    MR_INDEPENDENT_PATH=32u, MR_USB_RESERVED=64u, MR_WLAN_RESERVED=128u
};
#define MR_COOP_REQUIRED (MR_MEMORY_ISOLATED|MR_DMA_ISOLATED|MR_SCHEDULER_QUALIFIED|MR_POWER_THERMAL_PRESERVED|MR_GUEST_COOPERATES)
#define MR_EVIDENCE_ALL (MR_COOP_REQUIRED|MR_INDEPENDENT_PATH|MR_USB_RESERVED|MR_WLAN_RESERVED)

struct mr_plan {
    enum mr_guest guest;
    enum mr_placement placement;
    uint32_t retain;
};
struct mr_state {
    uint32_t epoch, owned, retained, pending_release;
    enum mr_guest guest;
    enum mr_placement placement;
    enum mr_phase phase;
    struct mr_plan next;
};

static inline int mr_plan_valid(struct mr_plan p,uint32_t evidence){
    if(p.guest<MR_PREBOOT||p.guest>MR_WINDOWS||
       p.placement<MR_LOCAL||p.placement>MR_EXTERNAL||
       (p.retain&~MR_ALL)||(evidence&~MR_EVIDENCE_ALL))return 0;
    if(p.guest==MR_PREBOOT)return p.placement==MR_LOCAL;
    if(p.placement==MR_LOCAL)return p.retain==0;
    if(!p.retain)return 0;
    /* Stock Horizon cannot promise cooperative access. External hardware
     * still needs proof that its physical path is genuinely independent. */
    if(p.placement==MR_COOPERATIVE){
        if(p.guest==MR_HORIZON||(evidence&MR_COOP_REQUIRED)!=MR_COOP_REQUIRED)return 0;
    }else if(!(evidence&MR_INDEPENDENT_PATH))return 0;
    if((p.retain&MR_USB)&&!(evidence&MR_USB_RESERVED))return 0;
    if((p.retain&MR_WLAN)&&!(evidence&MR_WLAN_RESERVED))return 0;
    return 1;
}
static inline int mr_init(struct mr_state *s,uint32_t epoch,uint32_t owned){
    if(!epoch||epoch==UINT32_MAX||(owned&~MR_ALL))return 0;
    *s=(struct mr_state){.epoch=epoch,.owned=owned,.guest=MR_PREBOOT,
        .placement=MR_LOCAL,.phase=MR_RUNNING};
    return 1;
}
static inline int mr_prepare(struct mr_state *s,uint32_t epoch,struct mr_plan plan,uint32_t evidence){
    if(s->phase!=MR_RUNNING||s->epoch!=epoch||epoch>=UINT32_MAX-1||
       !mr_plan_valid(plan,evidence)||(plan.retain&~s->owned))return 0;
    s->next=plan;s->retained=plan.retain;s->pending_release=s->owned&~plan.retain;
    s->phase=MR_QUIESCING;return 1;
}
/* The platform must report quiesced ownership AND drained DMA before
 * relinquishing any device. An incomplete report changes nothing. */
static inline int mr_quiesced(struct mr_state *s,uint32_t epoch,uint32_t released,uint32_t drained){
    if(s->phase!=MR_QUIESCING||s->epoch!=epoch||
       released!=s->pending_release||drained!=s->pending_release)return 0;
    s->owned=s->retained;s->pending_release=0;s->phase=MR_READY;return 1;
}
static inline int mr_commit(struct mr_state *s,uint32_t epoch,uint32_t evidence){
    if(s->phase!=MR_READY||s->epoch!=epoch||
       !mr_plan_valid(s->next,evidence)||s->owned!=s->next.retain)return 0;
    s->guest=s->next.guest;s->placement=s->next.placement;
    ++s->epoch;s->retained=0;s->phase=MR_RUNNING;return 1;
}
/* Abort is conservative. Before releasing resources, the old supervisor
 * may resume only if the platform certifies that nothing was relinquished.
 * After quiesce or ambiguous ownership, latch fault; never reclaim blindly. */
static inline int mr_abort(struct mr_state *s,uint32_t epoch,int unchanged){
    if(s->epoch!=epoch||(s->phase!=MR_QUIESCING&&s->phase!=MR_READY))return 0;
    if(s->phase==MR_QUIESCING&&unchanged==1){
        s->pending_release=s->retained=0;s->phase=MR_RUNNING;
    }else{
        s->owned=s->retained=s->pending_release=0;s->phase=MR_FAULT;
    }
    ++s->epoch;return 1;
}
static inline uint32_t mr_available(const struct mr_state *s,uint32_t epoch){
    return s->phase==MR_RUNNING&&s->epoch==epoch?s->owned:0;
}
#endif
