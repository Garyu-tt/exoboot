/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_STATUS_LINKS_H
#define EXO_STATUS_LINKS_H

/* These flags describe the passive USB service, not cable presence,
 * host enumeration, authenticated access, or browser reachability. */
enum exo_link_service_state {
    EXO_LINK_OFF, EXO_LINK_WAIT, EXO_LINK_DISCOVERY, EXO_LINK_MEAPI_READY
};
static inline enum exo_link_service_state
exo_link_service_state(unsigned requested, unsigned live, unsigned mux)
{
    if (!requested) return EXO_LINK_OFF;
    if (!live) return EXO_LINK_WAIT;
    return mux ? EXO_LINK_MEAPI_READY : EXO_LINK_DISCOVERY;
}
static inline const char *exo_link_service_label(enum exo_link_service_state state)
{
    switch (state) {
    case EXO_LINK_OFF: return "USB: idle";
    case EXO_LINK_WAIT: return "USB: wait";
    case EXO_LINK_DISCOVERY: return "USB: ready";
    case EXO_LINK_MEAPI_READY: return "MEAPI: ready";
    default: return "USB: ?";
    }
}
#endif
