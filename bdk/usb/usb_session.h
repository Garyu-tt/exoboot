/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_USB_SESSION_H
#define EXOBOOT_USB_SESSION_H

enum exo_usb_owner { EXO_USB_NONE = 0, EXO_USB_UMS, EXO_USB_HID, EXO_USB_EDCI_EXPERIMENT, EXO_USB_XDCI_EXPERIMENT };
enum exo_usb_phase { EXO_USB_IDLE = 0, EXO_USB_STARTING, EXO_USB_RUNNING, EXO_USB_STOPPING };
struct exo_usb_session {
    enum exo_usb_owner owner;
    enum exo_usb_phase phase;
};

static inline int exo_usb_acquire(struct exo_usb_session *s, enum exo_usb_owner owner)
{
    if (!s || s->phase != EXO_USB_IDLE || s->owner != EXO_USB_NONE ||
        (owner != EXO_USB_UMS && owner != EXO_USB_HID &&
         owner != EXO_USB_EDCI_EXPERIMENT && owner != EXO_USB_XDCI_EXPERIMENT))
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

/* Cooperative, single-threaded preboot gadget owner; not an OS handoff ABI. */
extern struct exo_usb_session exo_usb_gadget_session;
#endif
