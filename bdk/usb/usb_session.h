/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_USB_SESSION_H
#define EXOBOOT_USB_SESSION_H
#include <stdint.h>
#include "../storage/ld16_hold.h"

enum exo_usb_owner { EXO_USB_NONE = 0, EXO_USB_UMS, EXO_USB_HID, EXO_USB_REMOTE, EXO_USB_PASSIVE };
enum exo_usb_phase { EXO_USB_IDLE = 0, EXO_USB_STARTING, EXO_USB_RUNNING, EXO_USB_STOPPING };
struct exo_usb_session {
    enum exo_usb_owner owner;
    enum exo_usb_phase phase;
    uint32_t phy_epoch;
    unsigned phy_reserved,phy_quarantined;
};

/* A separate PHY owner can keep the shared hardware reserved even when no
 * gadget is running. This tests software exclusion only, never DMA idle. */
static inline int exo_usb_phy_available(const struct exo_usb_session *s)
{
    return s && !s->phy_reserved && !s->phy_quarantined;
}

static inline int exo_usb_acquire(struct exo_usb_session *s, enum exo_usb_owner owner)
{
    if (ld16_drivers_blocked()) return 0;
    if (!exo_usb_phy_available(s) || s->phase != EXO_USB_IDLE || s->owner != EXO_USB_NONE ||
        (owner != EXO_USB_UMS && owner != EXO_USB_HID && owner != EXO_USB_REMOTE && owner != EXO_USB_PASSIVE))
        return 0;
    s->owner = owner;
    s->phase = EXO_USB_STARTING;
    return 1;
}

static inline int exo_usb_running(struct exo_usb_session *s, enum exo_usb_owner owner)
{
    if (!s || s->owner != owner || owner == EXO_USB_NONE || s->phase != EXO_USB_STARTING)
        return 0;
    s->phase = EXO_USB_RUNNING;
    return 1;
}

static inline int exo_usb_stopping(struct exo_usb_session *s, enum exo_usb_owner owner)
{
    if (!s || s->owner != owner || owner == EXO_USB_NONE ||
        (s->phase != EXO_USB_STARTING && s->phase != EXO_USB_RUNNING))
        return 0;
    s->phase = EXO_USB_STOPPING;
    return 1;
}

static inline int exo_usb_release(struct exo_usb_session *s, enum exo_usb_owner owner)
{
    if (!s || s->owner != owner || owner == EXO_USB_NONE || s->phase != EXO_USB_STOPPING)
        return 0;
    s->owner = EXO_USB_NONE;
    s->phase = EXO_USB_IDLE;
    return 1;
}

/* Testable production seam for the only safe owner retirement order.  The
 * controller callback must perform the complete hardware teardown; ownership
 * is released only after an exact-positive readback.  Any missing callback,
 * invalid transition, or uncertain readback deliberately leaves the current
 * owner latched (STOPPING after teardown has begun). */
struct exo_usb_teardown_ops {
    void (*controller_teardown)(void *context);
    int (*hardware_is_quiesced)(void *context);
};

static inline int exo_usb_stop_teardown_release(
    struct exo_usb_session *s, enum exo_usb_owner owner,
    const struct exo_usb_teardown_ops *ops, void *context)
{
    if (!ops || !ops->controller_teardown || !ops->hardware_is_quiesced)
        return 0;
    if (!exo_usb_stopping(s, owner))
        return 0;

    ops->controller_teardown(context);
    if (ops->hardware_is_quiesced(context) != 1)
        return 0;

    return exo_usb_release(s, owner);
}

/* Shared PADCTL/UPHY exclusion. Software ownership only, not electrical
 * qualification. The caller must serialize all transitions, prove independent
 * recovery and finish USB teardown BEFORE reserving the shared PHY.
 * Never stop an active USB session implicitly. Zero is not a valid token. */
static inline uint32_t exo_usb_phy_reserve(struct exo_usb_session *s,
    unsigned recovery_ready)
{
    if (ld16_drivers_blocked()) return 0;
    if(!exo_usb_phy_available(s)||recovery_ready!=1||s->owner!=EXO_USB_NONE||
       s->phase!=EXO_USB_IDLE||s->phy_epoch==UINT32_MAX)return 0;
    s->phy_reserved=1;
    return ++s->phy_epoch;
}
static inline int exo_usb_phy_held(const struct exo_usb_session *s,uint32_t token)
{
    return s&&token&&s->phy_reserved==1&&!s->phy_quarantined&&
        s->phy_epoch==token&&s->owner==EXO_USB_NONE&&s->phase==EXO_USB_IDLE;
}
static inline int exo_usb_phy_quarantine(struct exo_usb_session *s,uint32_t token)
{
    if(!exo_usb_phy_held(s,token))return 0;
    s->phy_quarantined=1;
    return 1;
}
/* The recovery owner, not this API, must verify restoration of all
 * shared state. Quarantine intentionally cannot be cleared by software
 * release; a verified cold initialization must establish a new session. */
static inline int exo_usb_phy_release(struct exo_usb_session *s,uint32_t token,
    unsigned restored)
{
    if(restored!=1||!exo_usb_phy_held(s,token))return 0;
    s->phy_reserved=0;
    return 1;
}

/* MEAPI migration: foreground requests may suspend read-only discovery,
 * never another foreground client. Callback must complete release before
 * the requested owner can acquire. No direct owner reassignment. */
static inline int exo_usb_request(struct exo_usb_session *s,
    enum exo_usb_owner owner, void (*quiesce)(void *), void *ctx)
{
    if (ld16_drivers_blocked()) return 0;
    if (!exo_usb_phy_available(s) || (owner!=EXO_USB_UMS && owner!=EXO_USB_HID &&
               owner!=EXO_USB_REMOTE && owner!=EXO_USB_PASSIVE))
        return 0;
    if (s->owner==EXO_USB_PASSIVE && owner!=EXO_USB_PASSIVE && quiesce)
        quiesce(ctx);
    return exo_usb_acquire(s,owner);
}

/* Cooperative, single-threaded preboot gadget owner; not an OS handoff ABI. */
int meapi_usb_request(enum exo_usb_owner owner);
extern struct exo_usb_session exo_usb_gadget_session;
#endif
