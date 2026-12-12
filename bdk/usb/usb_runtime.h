/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_USB_RUNTIME_H
#define EXOBOOT_USB_RUNTIME_H
#include <usb/usb_transport.h>

enum exo_usb_runtime_stage {
    EXO_RT_IDLE, EXO_RT_POLL, EXO_RT_CANCEL, EXO_RT_FINISH,
    EXO_RT_RESULT, EXO_RT_HELD
};
struct exo_usb_runtime {
    struct exo_usb_transport transport;
    enum exo_usb_runtime_stage stage;
    enum exo_xfer_state terminal;
    uint32_t actual;
};

/* Initialize to zero and keep the context at a stable address.
 * No allocation, queue, callback or implicit controller teardown.
 * A backend call may still block; not qualified for an LVGL task. */
static inline int exo_runtime_submit(struct exo_usb_runtime *rt,
    usb_dir_t direction, void *buffer, uint32_t length, uint32_t budget_ms)
{
    if (!rt || rt->stage != EXO_RT_IDLE ||
        !exo_transport_start(&rt->transport, direction, buffer, length, budget_ms))
        return 0;
    rt->stage = EXO_RT_POLL;
    return 1;
}

static inline int exo_runtime_request_cancel(struct exo_usb_runtime *rt)
{
    if (!rt || (rt->stage != EXO_RT_POLL && rt->stage != EXO_RT_CANCEL))
        return 0;
    rt->stage = EXO_RT_CANCEL;
    return 1;
}

/* At most one backend operation per tick, not a wall-clock guarantee.
 * HELD is fail-closed: ownership and buffers are not discarded. */
static inline enum exo_usb_runtime_stage exo_runtime_step(struct exo_usb_runtime *rt)
{
    if (!rt)
        return EXO_RT_HELD;
    if (rt->stage == EXO_RT_IDLE || rt->stage == EXO_RT_RESULT || rt->stage == EXO_RT_HELD)
        return rt->stage;
    if (!exo_transport_owned(&rt->transport)) {
        rt->stage = EXO_RT_HELD;
        return rt->stage;
    }
    switch (rt->stage) {
    case EXO_RT_POLL: {
        enum exo_xfer_state state;
        if (!exo_transport_poll(&rt->transport, &state)) {
            rt->stage = EXO_RT_HELD;
        } else if (state == EXO_XFER_COMPLETE || state == EXO_XFER_CANCELLED) {
            rt->terminal = state;
            rt->stage = EXO_RT_FINISH;
        } else if (state == EXO_XFER_CANCEL_REQUIRED) {
            /* EDCI can retry hardware flush. XDCI must drain naturally. */
            if (rt->transport.owner == EXO_USB_EDCI_EXPERIMENT)
                rt->stage = EXO_RT_CANCEL;
        } else if (state != EXO_XFER_PENDING) {
            rt->stage = EXO_RT_HELD;
        }
        break;
    }
    case EXO_RT_CANCEL:
        /* A failed cancel may be retried after observing backend state. */
        exo_transport_cancel(&rt->transport);
        rt->stage = EXO_RT_POLL;
        break;
    case EXO_RT_FINISH:
        rt->stage = exo_transport_finish(&rt->transport, &rt->actual) ?
                    EXO_RT_RESULT : EXO_RT_HELD;
        break;
    default:
        rt->stage = EXO_RT_HELD;
        break;
    }
    return rt->stage;
}

static inline int exo_runtime_take_result(struct exo_usb_runtime *rt,
    enum exo_xfer_state *terminal, uint32_t *actual)
{
    if (!rt || rt->stage != EXO_RT_RESULT || !terminal || !actual)
        return 0;
    *terminal = rt->terminal;
    *actual = rt->actual;
    *rt = (struct exo_usb_runtime){0};
    return 1;
}
/* Remember an EDCI cancel first observed during POLL, not a later user
 * stop received while the controller is draining. The caller owns the latch. */
static inline void exo_hid_runtime_step(struct exo_usb_runtime *rt, bool user_cancel,
    bool *internal_cancel)
{
    enum exo_usb_runtime_stage prior = rt->stage;
    enum exo_usb_runtime_stage next = exo_runtime_step(rt);
    if (!user_cancel && prior == EXO_RT_POLL && next == EXO_RT_CANCEL)
        *internal_cancel = true;
}

/* A completed short report is an error. Acknowledged cancellation is
 * normal only after an explicit stop; a transport timeout must be visible. */
static inline int exo_hid_report_failed(enum exo_xfer_state terminal,
    uint32_t actual, uint32_t requested, int stopping)
{
    if (terminal == EXO_XFER_COMPLETE)
        return actual != requested;
    return terminal != EXO_XFER_CANCELLED || !stopping;
}
#endif
