/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_ZEPHYR_CAPABILITIES_H
#define EXO_ZEPHYR_CAPABILITIES_H
#include <stdint.h>
#include <stddef.h>

/* Presentation-only snapshot contract. Trusted local providers publish
 * observations, not commands or authorization. No dynamic allocation,
 * hardware access, or claim of runtime residency. One serialized owner
 * per registry; readers copy snapshots under that same serialization. */
#define EXO_ZCAP_ABI 1u
enum exo_zcap_id {
    EXO_ZCAP_MEDIA_INSPECT, EXO_ZCAP_MEDIA_HOTPLUG,
    EXO_ZCAP_USB_TOOLS, EXO_ZCAP_WIFI_PROFILES, EXO_ZCAP_WIFI_LINK,
    EXO_ZCAP_MEAPI_LOCAL, EXO_ZCAP_MEAPI_REMOTE,
    EXO_ZCAP_HARDWARE_INFO, EXO_ZCAP_DIAGNOSTICS,
    EXO_ZCAP_SETTINGS, EXO_ZCAP_POWER_MENU,
    EXO_ZCAP_ASMODEUS_TELEMETRY, EXO_ZCAP_ASMODEUS_POLICY,
    EXO_ZCAP_BLUETOOTH, EXO_ZCAP_AUDIO, EXO_ZCAP_DISPLAY,
    EXO_ZCAP_ETHERNET, EXO_ZCAP_COUNT
};
enum exo_zcap_owner {
    EXO_ZOWNER_NONE, EXO_ZOWNER_MEDIA, EXO_ZOWNER_CONNECTIVITY,
    EXO_ZOWNER_MEAPI, EXO_ZOWNER_PLATFORM, EXO_ZOWNER_ASMODEUS
};
enum exo_zcap_state {
    EXO_ZCAP_UNKNOWN, EXO_ZCAP_UNAVAILABLE, EXO_ZCAP_MENU_ONLY,
    EXO_ZCAP_READ_ONLY, EXO_ZCAP_READY, EXO_ZCAP_BUSY, EXO_ZCAP_FAULT
};
enum exo_zcap_context { EXO_ZCTX_PREBOOT=1, EXO_ZCTX_GUEST=2,
    EXO_ZCTX_NATIVE_OS=3 };
struct exo_zcap_entry {
    uint32_t generation;
    enum exo_zcap_state state;
};
struct exo_zcap_registry {
    uint32_t abi, epoch;
    enum exo_zcap_context context;
    struct exo_zcap_entry entries[EXO_ZCAP_COUNT];
};
static inline enum exo_zcap_owner exo_zcap_owner_for(unsigned id)
{
    switch(id){
    case EXO_ZCAP_MEDIA_INSPECT:case EXO_ZCAP_MEDIA_HOTPLUG:return EXO_ZOWNER_MEDIA;
    case EXO_ZCAP_USB_TOOLS:case EXO_ZCAP_WIFI_PROFILES:case EXO_ZCAP_WIFI_LINK:
    case EXO_ZCAP_BLUETOOTH:case EXO_ZCAP_ETHERNET:return EXO_ZOWNER_CONNECTIVITY;
    case EXO_ZCAP_MEAPI_LOCAL:case EXO_ZCAP_MEAPI_REMOTE:return EXO_ZOWNER_MEAPI;
    case EXO_ZCAP_HARDWARE_INFO:case EXO_ZCAP_DIAGNOSTICS:case EXO_ZCAP_SETTINGS:
    case EXO_ZCAP_POWER_MENU:case EXO_ZCAP_AUDIO:case EXO_ZCAP_DISPLAY:return EXO_ZOWNER_PLATFORM;
    case EXO_ZCAP_ASMODEUS_TELEMETRY:case EXO_ZCAP_ASMODEUS_POLICY:return EXO_ZOWNER_ASMODEUS;
    default:return EXO_ZOWNER_NONE;
    }
}
static inline int exo_zcap_valid(const struct exo_zcap_registry *r)
{return r&&r->abi==EXO_ZCAP_ABI&&r->epoch&&r->context>=EXO_ZCTX_PREBOOT&&r->context<=EXO_ZCTX_NATIVE_OS;}
/* Epoch must be unique over a provider session. Changing execution
 * context clears all observations and rejects old provider publications. */
static inline int exo_zcap_init(struct exo_zcap_registry *r,
    enum exo_zcap_context context,uint32_t epoch)
{
    if(!r||!epoch||context<EXO_ZCTX_PREBOOT||context>EXO_ZCTX_NATIVE_OS)return -1;
    *r=(struct exo_zcap_registry){.abi=EXO_ZCAP_ABI,.epoch=epoch,.context=context};
    return 0;
}
static inline int exo_zcap_transition(struct exo_zcap_registry *r,
    enum exo_zcap_context context)
{
    if(!exo_zcap_valid(r)||r->epoch==UINT32_MAX)return -1;
    return exo_zcap_init(r,context,r->epoch+1);
}
/* generation is a monotonically increasing observation sequence for
 * this capability in this epoch. No cross-provider overwrite. State
 * READY is an observation only, never permission to perform an action. */
static inline int exo_zcap_publish(struct exo_zcap_registry *r,
    unsigned id,enum exo_zcap_owner owner,uint32_t epoch,uint32_t generation,
    enum exo_zcap_state state)
{
    if(!exo_zcap_valid(r)||id>=EXO_ZCAP_COUNT||owner==EXO_ZOWNER_NONE||
       owner!=exo_zcap_owner_for(id)||epoch!=r->epoch||!generation||
       generation<=r->entries[id].generation||
       state<EXO_ZCAP_UNKNOWN||state>EXO_ZCAP_FAULT)return -1;
    r->entries[id]=(struct exo_zcap_entry){generation,state};return 0;
}
static inline enum exo_zcap_state exo_zcap_get(const struct exo_zcap_registry *r,unsigned id)
{
    if(!exo_zcap_valid(r)||id>=EXO_ZCAP_COUNT)return EXO_ZCAP_UNKNOWN;
    return r->entries[id].state;
}
static inline const char *exo_zcap_state_text(enum exo_zcap_state state)
{
    switch(state){
    case EXO_ZCAP_UNAVAILABLE:return "Unavailable";
    case EXO_ZCAP_MENU_ONLY:return "Native menu";
    case EXO_ZCAP_READ_ONLY:return "Read-only";
    case EXO_ZCAP_READY:return "Provider ready";
    case EXO_ZCAP_BUSY:return "Busy";
    case EXO_ZCAP_FAULT:return "Provider fault";
    default:return "Unverified";
    }
}
#endif
