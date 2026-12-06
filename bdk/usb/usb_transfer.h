/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_USB_TRANSFER_H
#define EXOBOOT_USB_TRANSFER_H
#include <stdint.h>
#include <stddef.h>

enum exo_xfer_state {
    EXO_XFER_IDLE, EXO_XFER_PENDING, EXO_XFER_COMPLETE,
    EXO_XFER_CANCEL_REQUIRED, EXO_XFER_CANCELLED
};
enum exo_xfer_observation {
    EXO_XFER_BUSY, EXO_XFER_DONE, EXO_XFER_FAULT
};

struct exo_usb_transfer {
    enum exo_xfer_state state;
    void *buffer;
    uint32_t requested, actual, started, budget;
};

/* A logical transfer record. Caller must hold the controller lease.
 * Clock units must match and budget must be below half the counter range.
 * No DMA submission or hardware cancellation is implied by these functions. */
static inline int exo_xfer_start(struct exo_usb_transfer *t, void *buffer,
                                uint32_t length, uint32_t now, uint32_t budget)
{
    if (!t || t->state != EXO_XFER_IDLE || !buffer || !length ||
        !budget || budget >= UINT32_C(0x80000000))
        return 0;
    t->buffer = buffer;
    t->requested = length;
    t->actual = 0;
    t->started = now;
    t->budget = budget;
    t->state = EXO_XFER_PENDING;
    return 1;
}

/* DONE must be supplied only after the backend confirms DMA completion
 * and performs the required cache maintenance. FAULT or timeout does not
 * establish DMA quiescence; the buffer remains reserved. */
static inline enum exo_xfer_state exo_xfer_poll(struct exo_usb_transfer *t,
        enum exo_xfer_observation observed, uint32_t actual, uint32_t now)
{
    if (t->state != EXO_XFER_PENDING)
        return t->state;
    if (observed == EXO_XFER_DONE && actual <= t->requested) {
        t->actual = actual;
        t->state = EXO_XFER_COMPLETE;
    } else if (observed != EXO_XFER_BUSY ||
               (uint32_t)(now - t->started) >= t->budget) {
        t->state = EXO_XFER_CANCEL_REQUIRED;
    }
    return t->state;
}

static inline int exo_xfer_cancel(struct exo_usb_transfer *t)
{
    if (!t || (t->state != EXO_XFER_PENDING &&
               t->state != EXO_XFER_CANCEL_REQUIRED))
        return 0;
    t->state = EXO_XFER_CANCEL_REQUIRED;
    return 1;
}

/* Explicit acknowledgment from the backend, not a cancellation request. */
static inline int exo_xfer_cancel_ack(struct exo_usb_transfer *t, int dma_quiesced)
{
    if (!t || t->state != EXO_XFER_CANCEL_REQUIRED || !dma_quiesced)
        return 0;
    t->state = EXO_XFER_CANCELLED;
    return 1;
}

static inline int exo_xfer_finish(struct exo_usb_transfer *t, uint32_t *actual)
{
    if (!t || (t->state != EXO_XFER_COMPLETE && t->state != EXO_XFER_CANCELLED))
        return 0;
    if (actual)
        *actual = t->state == EXO_XFER_COMPLETE ? t->actual : 0;
    *t = (struct exo_usb_transfer){0};
    return 1;
}
#endif
