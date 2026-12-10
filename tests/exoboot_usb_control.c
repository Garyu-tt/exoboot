/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include "../exoboot/remote/usb_control.h"
int main(void)
{
    usb_ctrl_setup_t q={0x80,USB_REQUEST_GET_DESCRIPTOR,0x100,0,18};
    assert(exo_usb_control_allowed(&q));
    q.wValue=0x200;q.wLength=255;assert(exo_usb_control_allowed(&q));
    q.wLength=65535;assert(!exo_usb_control_allowed(&q));
    q.wLength=32;q.wValue=0x300;assert(exo_usb_control_allowed(&q));
    q.wValue=0xf00;assert(!exo_usb_control_allowed(&q));
    q=(usb_ctrl_setup_t){0x00,USB_REQUEST_SET_CONFIGURATION,1,0,0};assert(exo_usb_control_allowed(&q));
    q.wValue=2;assert(!exo_usb_control_allowed(&q));
    q=(usb_ctrl_setup_t){0xa1,USB_REQUEST_BULK_GET_MAX_LUN,0,0,1};assert(!exo_usb_control_allowed(&q));
    q=(usb_ctrl_setup_t){0xc0,USB_REQUEST_GET_MS_DESCRIPTOR,0,4,40};assert(exo_usb_control_allowed(&q));
    q.wIndex=5;q.bmRequestType=0xc1;assert(exo_usb_control_allowed(&q));
    q.wValue=1;assert(!exo_usb_control_allowed(&q));
    q.wValue=0;q.wLength=65535;assert(!exo_usb_control_allowed(&q));
    q=(usb_ctrl_setup_t){0x80,USB_REQUEST_GET_DESCRIPTOR,0x3ee,0,18};assert(exo_usb_control_allowed(&q));
    q.wValue=0x301;assert(!exo_usb_control_allowed(&q));
    q.wValue=0x303;assert(!exo_usb_control_allowed(&q));
    q.wValue=0x302;q.wIndex=0x409;assert(exo_usb_control_allowed(&q));
    q=(usb_ctrl_setup_t){0x80,USB_REQUEST_GET_CONFIGURATION,0,0,1};assert(exo_usb_control_allowed(&q));
    q.wLength=2;assert(!exo_usb_control_allowed(&q));
    q=(usb_ctrl_setup_t){0x02,USB_REQUEST_CLEAR_FEATURE,0,0x81,0};assert(exo_usb_control_allowed(&q));
    q.wIndex=0;assert(!exo_usb_control_allowed(&q));
    assert(!exo_usb_control_allowed(0));return 0;
}
