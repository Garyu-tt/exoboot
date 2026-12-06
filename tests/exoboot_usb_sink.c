/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/remote/usb_sink.h"
static unsigned calls,mode;
static int mock_write(u8 *p,u32 n,u32 *done,u32 timeout)
{
    assert((uintptr_t)p%USB_EP_BUFFER_ALIGN==0);
    assert(timeout==USB_XFER_SYNCED_CMD);
    calls++;*done=mode==1?n-1:n;
    return mode==2?USB_ERROR_TIMEOUT:0;
}
int main(void)
{
    static unsigned char packet[USB_EP_BUFFER_MAX_SIZE+USB_EP_BUFFER_ALIGN]
        __attribute__((aligned(USB_EP_BUFFER_ALIGN)));
    usb_ops_t ops={0};ops.usb_device_ep1_in_write=mock_write;
    struct exo_usb_sink s={0};
    struct exo_remote_frame f={EXO_REMOTE_HELLO,0,0};
    assert(!exo_remote_encode(packet,sizeof packet,&f));
    assert(exo_usb_sink_begin(&s,&ops,0,1)==-1);
    assert(exo_usb_sink_begin(&s,&ops,1,0)==-1);
    assert(exo_usb_sink_write(&s,packet,16)==-1&&!calls);
    assert(!exo_usb_sink_begin(&s,&ops,1,1));
    assert(!exo_usb_sink_write(&s,packet,16)&&calls==1);
    mode=1;assert(exo_usb_sink_write(&s,packet,16)==-1&&calls==2&&s.failed);
    mode=0;assert(exo_usb_sink_write(&s,packet,16)==-1&&calls==2);
    exo_usb_sink_end(&s);assert(!s.active);
    assert(!exo_usb_sink_begin(&s,&ops,1,1));
    assert(exo_usb_sink_write(&s,packet+1,16)==-1&&calls==2);
    assert(!exo_usb_sink_begin(&s,&ops,1,1));
    assert(exo_usb_sink_write(&s,packet,USB_EP_BUFFER_MAX_SIZE+1u)==-1&&calls==2);
    assert(!exo_usb_sink_begin(&s,&ops,1,1));
    assert(exo_usb_sink_write(&s,packet,15)==-1&&calls==2);
    assert(!exo_usb_sink_begin(&s,&ops,1,1));
    mode=2;assert(exo_usb_sink_write(&s,packet,16)==-1&&calls==3);
    puts("BDK USB sink contract PASS");return 0;
}
