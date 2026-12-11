/* SPDX-License-Identifier: GPL-2.0-only */
#include <usb/usb_runtime.h>

struct exo_usb_session exo_usb_gadget_session;
static struct exo_usb_transfer edci, xdci;
static unsigned edci_calls, xdci_calls;

#define MOCK(prefix, record, calls) \
int exo_##prefix##_start(usb_dir_t d, void *b, uint32_t n, uint32_t ms) \
{ (void)d; ++calls; return exo_xfer_start(&record, b, n, 0, ms); } \
enum exo_xfer_state exo_##prefix##_poll(void) { return record.state; } \
int exo_##prefix##_cancel(void) { return exo_xfer_cancel(&record); } \
int exo_##prefix##_finish(uint32_t *n) { return exo_xfer_finish(&record, n); }
MOCK(edci, edci, edci_calls)
MOCK(xdci, xdci, xdci_calls)

int main(void)
{
    assert(!exo_hid_report_failed(EXO_XFER_COMPLETE, 32, 32, 0));
    assert(exo_hid_report_failed(EXO_XFER_COMPLETE, 31, 32, 0));
    assert(exo_hid_report_failed(EXO_XFER_COMPLETE, 31, 32, 1));
    assert(!exo_hid_report_failed(EXO_XFER_CANCELLED, 0, 32, 1));
    assert(exo_hid_report_failed(EXO_XFER_CANCELLED, 0, 32, 0));
    assert(exo_hid_report_failed(EXO_XFER_CANCEL_REQUIRED, 0, 32, 1));
    unsigned char buffer[64];
    struct exo_usb_transport t = {0};
    enum exo_xfer_state state = EXO_XFER_PENDING;
    uint32_t actual = 99;
    assert(!exo_transport_start(&t, USB_DIR_IN, buffer, 64, 10));
    assert(exo_usb_acquire(&exo_usb_gadget_session, EXO_USB_EDCI_EXPERIMENT));
    assert(exo_usb_running(&exo_usb_gadget_session, EXO_USB_EDCI_EXPERIMENT));
    assert(exo_transport_start(&t, USB_DIR_IN, buffer, 64, 10));
    assert(edci_calls == 1 && !xdci_calls);
    assert(!exo_transport_start(&t, USB_DIR_OUT, buffer, 64, 10));
    struct exo_usb_transport copy = t;
    assert(!exo_transport_poll(&copy, &state));
    assert(!exo_usb_stopping(&exo_usb_gadget_session, EXO_USB_EDCI_EXPERIMENT));
    assert(exo_transport_poll(&t, &state) && state == EXO_XFER_PENDING);
    assert(!exo_transport_finish(&t, &actual));
    assert(exo_xfer_poll(&edci, EXO_XFER_DONE, 32, 1) == EXO_XFER_COMPLETE);
    assert(exo_transport_finish(&t, &actual) && actual == 32);

    /* Internal EDCI timeout: report it only after hardware acknowledges
     * quiescence and the runtime has released the report buffer. */
    struct exo_usb_runtime timed_out = {0};
    assert(exo_runtime_submit(&timed_out, USB_DIR_IN, buffer, 64, 10));
    assert(exo_xfer_poll(&edci, EXO_XFER_BUSY, 0, 10) == EXO_XFER_CANCEL_REQUIRED);
    bool internal_cancel = false;
    exo_hid_runtime_step(&timed_out, false, &internal_cancel);
    assert(timed_out.stage == EXO_RT_CANCEL && internal_cancel);
    assert(exo_runtime_step(&timed_out) == EXO_RT_POLL);
    assert(!exo_runtime_take_result(&timed_out, &state, &actual));
    assert(!exo_usb_stopping(&exo_usb_gadget_session, EXO_USB_EDCI_EXPERIMENT));
    assert(exo_usb_gadget_session.transfer_pin == &timed_out.transport);
    assert(!exo_xfer_cancel_ack(&edci, 0));
    assert(exo_xfer_cancel_ack(&edci, 1));
    assert(exo_runtime_step(&timed_out) == EXO_RT_FINISH);
    assert(exo_runtime_step(&timed_out) == EXO_RT_RESULT);
    assert(exo_runtime_take_result(&timed_out, &state, &actual));
    assert(state == EXO_XFER_CANCELLED && actual == 0);
    assert(exo_hid_report_failed(state, actual, 64, 0));
    assert(!exo_hid_report_failed(state, actual, 64, 1));
    bool stopping = true; /* Stop arrived after the timeout. */
    assert(exo_hid_report_failed(state, actual, 64, stopping && !internal_cancel));
    assert(!exo_usb_gadget_session.transfer_pin);

    /* A user cancellation first, without a transport timeout, is normal. */
    struct exo_usb_runtime user_stop = {0};
    internal_cancel = false;
    assert(exo_runtime_submit(&user_stop, USB_DIR_IN, buffer, 64, 10));
    assert(exo_runtime_request_cancel(&user_stop));
    exo_hid_runtime_step(&user_stop, true, &internal_cancel);
    assert(user_stop.stage == EXO_RT_POLL && !internal_cancel);
    assert(!exo_runtime_take_result(&user_stop, &state, &actual));
    assert(exo_usb_gadget_session.transfer_pin == &user_stop.transport);
    assert(exo_xfer_cancel_ack(&edci, 1));
    exo_hid_runtime_step(&user_stop, true, &internal_cancel);
    exo_hid_runtime_step(&user_stop, true, &internal_cancel);
    assert(exo_runtime_take_result(&user_stop, &state, &actual));
    assert(state == EXO_XFER_CANCELLED && !internal_cancel);
    assert(!exo_hid_report_failed(state, actual, 64, stopping && !internal_cancel));

    /* A short report completes normally at the transport boundary but is
     * still a HID error. Never inspect it before result/lease release. */
    struct exo_usb_runtime short_report = {0};
    assert(exo_runtime_submit(&short_report, USB_DIR_IN, buffer, 64, 10));
    assert(exo_runtime_step(&short_report) == EXO_RT_POLL);
    assert(exo_xfer_poll(&edci, EXO_XFER_DONE, 63, 1) == EXO_XFER_COMPLETE);
    assert(exo_runtime_step(&short_report) == EXO_RT_FINISH);
    assert(exo_usb_gadget_session.transfer_pin == &short_report.transport);
    assert(!exo_runtime_take_result(&short_report, &state, &actual));
    assert(exo_runtime_step(&short_report) == EXO_RT_RESULT);
    assert(!exo_usb_gadget_session.transfer_pin);
    assert(exo_runtime_take_result(&short_report, &state, &actual));
    assert(state == EXO_XFER_COMPLETE && actual == 63);
    assert(exo_hid_report_failed(state, actual, 64, 0));
    assert(exo_usb_stopping(&exo_usb_gadget_session, EXO_USB_EDCI_EXPERIMENT));
    assert(exo_usb_release(&exo_usb_gadget_session, EXO_USB_EDCI_EXPERIMENT));
    assert(exo_usb_acquire(&exo_usb_gadget_session, EXO_USB_XDCI_EXPERIMENT));
    assert(exo_usb_running(&exo_usb_gadget_session, EXO_USB_XDCI_EXPERIMENT));
    assert(exo_transport_start(&t, USB_DIR_OUT, buffer, 64, 10));
    assert(xdci_calls == 1 && edci_calls == 4);
    assert(exo_transport_cancel(&t));
    assert(exo_transport_poll(&t, &state) && state == EXO_XFER_CANCEL_REQUIRED);
    assert(!exo_transport_finish(&t, &actual));
    /* Simulate lost lease; the context stays pinned, never switches backend. */
    exo_usb_gadget_session.owner = EXO_USB_EDCI_EXPERIMENT;
    assert(!exo_transport_poll(&t, &state) && state == EXO_XFER_CANCEL_REQUIRED);
    assert(!exo_transport_finish(&t, &actual));
    assert(t.owner == EXO_USB_XDCI_EXPERIMENT && xdci.buffer == buffer);
    exo_usb_gadget_session.owner = EXO_USB_XDCI_EXPERIMENT;
    assert(exo_xfer_cancel_ack(&xdci, 1));
    assert(exo_transport_finish(&t, &actual) && !actual);
    assert(t.owner == EXO_USB_NONE);
    assert(!exo_usb_gadget_session.transfer_pin);

    struct exo_usb_runtime rt = {0};
    assert(exo_runtime_submit(&rt, USB_DIR_OUT, buffer, 64, 10));
    assert(!exo_runtime_submit(&rt, USB_DIR_OUT, buffer, 64, 10));
    assert(exo_runtime_step(&rt) == EXO_RT_POLL);
    assert(exo_runtime_request_cancel(&rt));
    assert(exo_runtime_step(&rt) == EXO_RT_POLL);
    assert(exo_runtime_step(&rt) == EXO_RT_POLL);
    assert(!exo_runtime_take_result(&rt, &state, &actual));
    assert(!exo_usb_stopping(&exo_usb_gadget_session, EXO_USB_XDCI_EXPERIMENT));
    assert(exo_xfer_cancel_ack(&xdci, 1));
    assert(exo_runtime_step(&rt) == EXO_RT_FINISH);
    assert(exo_runtime_step(&rt) == EXO_RT_RESULT);
    assert(exo_runtime_take_result(&rt, &state, &actual));
    assert(state == EXO_XFER_CANCELLED && actual == 0);
    assert(rt.stage == EXO_RT_IDLE);
    assert(exo_runtime_submit(&rt, USB_DIR_IN, buffer, 64, 10));
    assert(exo_xfer_poll(&xdci, EXO_XFER_DONE, 16, 1) == EXO_XFER_COMPLETE);
    assert(exo_runtime_step(&rt) == EXO_RT_FINISH);
    assert(exo_runtime_step(&rt) == EXO_RT_RESULT);
    assert(exo_runtime_take_result(&rt, &state, &actual));
    assert(state == EXO_XFER_COMPLETE && actual == 16);
    assert(exo_runtime_submit(&rt, USB_DIR_IN, buffer, 64, 10));
    exo_usb_gadget_session.owner = EXO_USB_EDCI_EXPERIMENT;
    assert(exo_runtime_step(&rt) == EXO_RT_HELD);
    assert(!exo_runtime_take_result(&rt, &state, &actual));
    assert(exo_usb_gadget_session.transfer_pin == &rt.transport);
    assert(!exo_runtime_submit(&rt, USB_DIR_IN, buffer, 64, 10));
    return 0;
}
