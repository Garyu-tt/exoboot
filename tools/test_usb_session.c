/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include "../bdk/usb/usb_session.h"

int main(void)
{
    struct exo_usb_session s = {0};
    assert(!exo_usb_acquire(&s, EXO_USB_NONE));
    assert(exo_usb_acquire(&s, EXO_USB_UMS));
    assert(!exo_usb_acquire(&s, EXO_USB_HID));
    assert(!exo_usb_release(&s, EXO_USB_UMS));
    assert(!exo_usb_running(&s, EXO_USB_HID));
    assert(exo_usb_running(&s, EXO_USB_UMS));
    assert(!exo_usb_acquire(&s, EXO_USB_UMS));
    assert(!exo_usb_stopping(&s, EXO_USB_HID));
    assert(exo_usb_stopping(&s, EXO_USB_UMS));
    assert(!exo_usb_acquire(&s, EXO_USB_HID));
    assert(exo_usb_release(&s, EXO_USB_UMS));
    assert(exo_usb_acquire(&s, EXO_USB_HID));
    /* Initialization failed before enumeration. */
    assert(exo_usb_stopping(&s, EXO_USB_HID));
    assert(exo_usb_release(&s, EXO_USB_HID));
    assert(!exo_usb_release(&s, EXO_USB_HID));
    assert(s.phase == EXO_USB_IDLE && s.owner == EXO_USB_NONE);
    assert(exo_usb_acquire(&s, EXO_USB_EDCI_EXPERIMENT));
    assert(!exo_usb_acquire(&s, EXO_USB_UMS));
    assert(exo_usb_running(&s, EXO_USB_EDCI_EXPERIMENT));
    assert(exo_usb_stopping(&s, EXO_USB_EDCI_EXPERIMENT));
    assert(exo_usb_release(&s, EXO_USB_EDCI_EXPERIMENT));
    assert(exo_usb_acquire(&s, EXO_USB_XDCI_EXPERIMENT));
    assert(!exo_usb_acquire(&s, EXO_USB_EDCI_EXPERIMENT));
    assert(exo_usb_running(&s, EXO_USB_XDCI_EXPERIMENT));
    assert(exo_usb_stopping(&s, EXO_USB_XDCI_EXPERIMENT));
    assert(exo_usb_release(&s, EXO_USB_XDCI_EXPERIMENT));
    return 0;
}
