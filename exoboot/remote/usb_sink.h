/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_USB_SINK_H
#define EXO_USB_SINK_H
#include "frame.h"
#include <usb/usbd.h>

/* Adapter for an ALREADY configured, exclusively owned EXR bulk interface.
 * Never pass an active UMS/HID controller. This is not an enumerator.
 * Local consent and exclusive ownership are caller responsibilities.
 * The caller must terminate the controller after any failed transfer.
 * No implicit retries (a partial packet would corrupt the stream). */
struct exo_usb_sink {
    usb_ops_t *ops;
    unsigned active, failed;
};
static inline int exo_usb_sink_begin(struct exo_usb_sink *s,usb_ops_t *ops,
    int local_consent,int dedicated_configured)
{
    if(!s || !ops || !ops->usb_device_ep1_in_write ||
        !local_consent || !dedicated_configured)return -1;
    *s=(struct exo_usb_sink){ops,1,0};
    return 0;
}
static inline void exo_usb_sink_end(struct exo_usb_sink *s)
{
    if(s)s->active=0;
}
static inline int exo_usb_sink_write(void *ctx,const void *data,size_t n)
{
    struct exo_usb_sink *s=ctx;
    if(!s || !s->active || s->failed)return -1;
    struct exo_remote_frame frame;
    if(!data || (uintptr_t)data%USB_EP_BUFFER_ALIGN ||
        n>USB_EP_BUFFER_MAX_SIZE || exo_remote_decode(data,n,&frame)){
        s->failed=1;return -1;
    }
    u32 transferred=0;
    int rc=s->ops->usb_device_ep1_in_write((u8 *)data,(u32)n,
        &transferred,USB_XFER_SYNCED_CMD);
    if(rc || transferred!=n){
        s->failed=1;return -1;
    }
    return 0;
}
#endif
