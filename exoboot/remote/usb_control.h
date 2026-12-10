/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_USB_CONTROL_H
#define EXO_USB_CONTROL_H
#include <usb/usbd.h>
/* Narrow standard EP0 allowlist for the experimental EXR USB2 gadget.
 * Only fixed WinUSB discovery descriptors; no other vendor/class requests.
 * Restrict lengths before entering legacy EP0 buffer handling. */
static inline int exo_usb_control_allowed(const usb_ctrl_setup_t *q)
{
    if(!q)return 0;
    switch(q->bmRequestType){
    case 0x00:
        if(q->wIndex||q->wLength)return 0;
        return (q->bRequest==USB_REQUEST_SET_ADDRESS && q->wValue<=127) ||
               (q->bRequest==USB_REQUEST_SET_CONFIGURATION && q->wValue<=1);
    case 0x80:
        if(q->bRequest==USB_REQUEST_GET_DESCRIPTOR && (q->wValue>>8)==3){
            unsigned index=q->wValue&255;
            return q->wLength<=255 &&
                   ((index==0 && q->wIndex==0) ||
                    (index==2 && (q->wIndex==0||q->wIndex==0x409)) ||
                    (index==0xee && q->wIndex==0));
        }
        if(q->wIndex)return 0;
        if(q->bRequest==USB_REQUEST_GET_DESCRIPTOR){
            unsigned type=q->wValue>>8;
            return !(q->wValue&255) && q->wLength<=USB_TD_BUFFER_PAGE_SIZE &&
                   (type==1||type==2||type==6||type==7);
        }
        return !q->wValue &&
            ((q->bRequest==USB_REQUEST_GET_STATUS && q->wLength==2) ||
             (q->bRequest==USB_REQUEST_GET_CONFIGURATION && q->wLength==1));
    case 0xc0:
    case 0xc1:
        return q->bRequest==USB_REQUEST_GET_MS_DESCRIPTOR && !q->wValue &&
            q->wLength<=USB_TD_BUFFER_PAGE_SIZE &&
            ((q->bmRequestType==0xc0 && q->wIndex==4)||q->wIndex==5);
    case 0x01:
        return q->bRequest==USB_REQUEST_SET_INTERFACE &&
            !q->wIndex&&!q->wValue&&!q->wLength;
    case 0x81:
        return !q->wValue&&!q->wIndex &&
            ((q->bRequest==USB_REQUEST_GET_INTERFACE&&q->wLength==1) ||
             (q->bRequest==USB_REQUEST_GET_STATUS&&q->wLength==2));
    case 0x82:
        return !q->wValue && q->wLength==2 &&
            q->bRequest==USB_REQUEST_GET_STATUS &&
            (q->wIndex==0||q->wIndex==0x80||q->wIndex==1||q->wIndex==0x81);
    case 0x02:
        return !q->wValue&&!q->wLength &&
            (q->wIndex==1||q->wIndex==0x81) &&
            (q->bRequest==USB_REQUEST_CLEAR_FEATURE||q->bRequest==USB_REQUEST_SET_FEATURE);
    default:return 0;
    }
}
#endif
