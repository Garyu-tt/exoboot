/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include "../bdk/usb/usb_transfer.h"

int main(void)
{
    struct exo_usb_transfer t = {0};
    unsigned char buffer[64];
    uint32_t actual = 99;
    assert(!exo_xfer_start(&t, buffer, 64, 0, 0));
    assert(!exo_xfer_start(&t, buffer, 64, 0, UINT32_C(0x80000000)));
    assert(exo_xfer_start(&t, buffer, 64, UINT32_MAX - 4, 10));
    assert(!exo_xfer_start(&t, buffer, 64, 0, 1));
    assert(!exo_xfer_finish(&t, &actual));
    assert(exo_xfer_poll(&t, EXO_XFER_BUSY, 0, 3) == EXO_XFER_PENDING);
    assert(exo_xfer_poll(&t, EXO_XFER_BUSY, 0, 5) == EXO_XFER_CANCEL_REQUIRED);
    assert(t.buffer == buffer && actual == 99);
    assert(!exo_xfer_finish(&t, &actual));
    assert(!exo_xfer_cancel_ack(&t, 0));
    assert(exo_xfer_cancel_ack(&t, 1));
    assert(exo_xfer_finish(&t, &actual) && !actual && !t.buffer);
    assert(exo_xfer_start(&t, buffer, 64, 10, 10));
    assert(exo_xfer_poll(&t, EXO_XFER_DONE, 31, 11) == EXO_XFER_COMPLETE);
    assert(exo_xfer_finish(&t, &actual) && actual == 31);
    assert(exo_xfer_start(&t, buffer, 64, 10, 10));
    assert(exo_xfer_poll(&t, EXO_XFER_DONE, 65, 11) == EXO_XFER_CANCEL_REQUIRED);
    assert(!exo_xfer_finish(&t, &actual));
    assert(exo_xfer_cancel_ack(&t, 1));
    assert(exo_xfer_finish(&t, 0));
    assert(exo_xfer_start(&t, buffer, 64, 10, 10));
    assert(exo_xfer_cancel(&t));
    assert(exo_xfer_poll(&t, EXO_XFER_DONE, 64, 12) == EXO_XFER_CANCEL_REQUIRED);
    assert(exo_xfer_cancel_ack(&t, 1));
    assert(exo_xfer_finish(&t, 0));
    assert(exo_xfer_start(&t, buffer, 64, 10, 10));
    assert(exo_xfer_poll(&t, EXO_XFER_FAULT, 0, 11) == EXO_XFER_CANCEL_REQUIRED);
    assert(!exo_xfer_finish(&t, 0));
    assert(exo_xfer_cancel_ack(&t, 1));
    assert(exo_xfer_finish(&t, 0));
    return 0;
}
