/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EDCI_SNAPSHOT_H
#define EXO_EDCI_SNAPSHOT_H
#include "export.h"
#include "usb_sink.h"
/* One-shot EDCI session. The caller owns a stable CPU-visible snapshot,
 * scratch, physical controller exclusivity and valid USB identifiers.
 * No UI caller or default IDs. Cancel is checked between blocking operations;
 * enumeration and individual transfers retain BDK's own timeout semantics.
 * No OUT endpoint reads, input commands or background capture. */
typedef int (*exo_usb_cancel)(void *);
struct exo_edci_sink {
    struct exo_usb_sink usb;
    exo_usb_cancel cancelled;
    void *cancel_context;
};
static inline int exo_edci_packet(void *ctx,const void *data,size_t n)
{
    struct exo_edci_sink *s=ctx;
    if(s->cancelled(s->cancel_context))return -1;
    if(s->usb.ops->usbd_handle_ep0_ctrl_setup(NULL))return -1;
    if(s->usb.ops->usb_device_get_suspended())return -1;
    return exo_usb_sink_write(&s->usb,data,n);
}
static inline int exo_edci_snapshot(const struct exo_fb_view *v,uint32_t frame_id,
    void *scratch,size_t capacity,u16 vid,u16 pid,int consent,int exclusive,
    exo_usb_cancel cancelled,void *context)
{
    if(!consent||!exclusive||!cancelled||!v||!v->pixels||!scratch||
       (uintptr_t)scratch%USB_EP_BUFFER_ALIGN||
       capacity>USB_EP_BUFFER_MAX_SIZE||capacity<=EXO_REMOTE_HEADER+EXO_FB_META||
       !vid||!pid||vid==0xffff||pid==0xffff||cancelled(context))return -1;
    /* Preflight the entire source geometry and packet capacity before USB init. */
    if(!exo_fb_pack(v,frame_id,0,1,(unsigned char *)scratch+EXO_REMOTE_HEADER,
                   capacity-EXO_REMOTE_HEADER))return -1;
    usb_ops_t ops={0};
    usb_device_get_ops(&ops);
    if(!ops.usb_device_init||!ops.usbd_end||!ops.usb_device_ep1_in_write||
       !ops.usbd_handle_ep0_ctrl_setup||!ops.usb_device_get_suspended)return -1;
    if(ops.usb_device_init()){
        ops.usbd_end(false,true);
        return -1;
    }
    int result=-1;
    struct exo_edci_sink s={0};
    s.cancelled=cancelled;s.cancel_context=context;
    if(!cancelled(context)&&!usb_device_enumerate_exr(vid,pid,true)&&
       !cancelled(context)&&!exo_usb_sink_begin(&s.usb,&ops,1,1))
        result=exo_frame_export(v,frame_id,scratch,capacity,exo_edci_packet,&s);
    exo_usb_sink_end(&s.usb);
    ops.usbd_end(true,false);
    return result;
}
#endif
