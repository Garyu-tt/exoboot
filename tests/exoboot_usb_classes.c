/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <usb/usbd.h>
int main(void)
{
    assert(!usb_gadget_is_hid(USB_GADGET_UMS));
    assert(usb_gadget_is_hid(USB_GADGET_HID_GAMEPAD));
    assert(usb_gadget_is_hid(USB_GADGET_HID_TOUCHPAD));
    assert(!usb_gadget_is_hid((usb_gadget_type)3));
    assert(!usb_gadget_is_hid((usb_gadget_type)255));
    return 0;
}
