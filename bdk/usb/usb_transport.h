/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_USB_TRANSPORT_H
#define EXOBOOT_USB_TRANSPORT_H
#include <usb/usb_session.h>
#include <usb/usb_edci_transfer.h>
#include <usb/usb_xdci_transfer.h>

/* One context per exclusive controller lease. Initialize to zero.
 * The owner is pinned until finish succeeds. Caller must not release
 * or change the lease while active. No production scheduler uses this yet. */
struct exo_usb_transport {
    enum exo_usb_owner owner;
};

static inline int exo_transport_owned(const struct exo_usb_transport *t)
{
    return t && (t->owner == EXO_USB_EDCI_EXPERIMENT ||
                 t->owner == EXO_USB_XDCI_EXPERIMENT) &&
           exo_usb_gadget_session.owner == t->owner &&
           exo_usb_gadget_session.phase == EXO_USB_RUNNING &&
           exo_usb_gadget_session.transfer_pin == t;
}

static inline int exo_transport_start(struct exo_usb_transport *t,
    usb_dir_t direction, void *buffer, uint32_t length, uint32_t budget_ms)
{
    if (!t || t->owner != EXO_USB_NONE)
        return 0;
    t->owner = exo_usb_gadget_session.owner;
    if (!exo_usb_pin_transfer(&exo_usb_gadget_session, t->owner, t)) {
        t->owner = EXO_USB_NONE;
        return 0;
    }
    int accepted = t->owner == EXO_USB_EDCI_EXPERIMENT ?
        exo_edci_start(direction, buffer, length, budget_ms) :
        exo_xdci_start(direction, buffer, length, budget_ms);
    if (!accepted) {
        exo_usb_unpin_transfer(&exo_usb_gadget_session, t->owner, t);
        t->owner = EXO_USB_NONE;
    }
    return accepted;
}

/* Return 0 on lost lease or invalid arguments; never report IDLE
 * or release the buffer in that case. */
static inline int exo_transport_poll(const struct exo_usb_transport *t,
                                    enum exo_xfer_state *state)
{
    if (!state || !exo_transport_owned(t))
        return 0;
    *state = t->owner == EXO_USB_EDCI_EXPERIMENT ?
        exo_edci_poll() : exo_xdci_poll();
    return 1;
}

/* Return indicates request acceptance, not completed cancellation.
 * Always poll and finish; XDCI can drain on natural completion only. */
static inline int exo_transport_cancel(const struct exo_usb_transport *t)
{
    if (!exo_transport_owned(t))
        return 0;
    return t->owner == EXO_USB_EDCI_EXPERIMENT ?
        exo_edci_cancel() : exo_xdci_cancel();
}

static inline int exo_transport_finish(struct exo_usb_transport *t, uint32_t *actual)
{
    if (!exo_transport_owned(t))
        return 0;
    int done = t->owner == EXO_USB_EDCI_EXPERIMENT ?
        exo_edci_finish(actual) : exo_xdci_finish(actual);
    if (done) {
        exo_usb_unpin_transfer(&exo_usb_gadget_session, t->owner, t);
        t->owner = EXO_USB_NONE;
    }
    return done;
}
#endif
