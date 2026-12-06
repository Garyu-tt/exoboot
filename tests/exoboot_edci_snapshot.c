/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/remote/edci_snapshot.h"
static unsigned inits,enums,ends,writes,fail_init,fail_enum,fail_write,abort_after,fail_control,is_suspended;
static int init(void){inits++;return fail_init;}
static void end(bool reset,bool only){ends++;assert(reset!=only);}
static int control(u32 *p){(void)p;return fail_control;}
static bool suspended(void){return is_suspended!=0;}
static int write_packet(u8 *p,u32 n,u32 *done,u32 timeout)
{
    struct exo_remote_frame f;
    assert(timeout==USB_XFER_SYNCED_CMD);
    assert(!exo_remote_decode(p,n,&f));
    writes++;*done=n;return fail_write;
}
void usb_device_get_ops(usb_ops_t *ops)
{
    *ops=(usb_ops_t){0};
    ops->usb_device_init=init;ops->usbd_end=end;
    ops->usb_device_ep1_in_write=write_packet;
    ops->usbd_handle_ep0_ctrl_setup=control;
    ops->usb_device_get_suspended=suspended;
}
int usb_device_enumerate_exr(u16 vid,u16 pid,bool consent)
{assert(vid==1&&pid==2&&consent);enums++;return fail_enum;}
static int cancel(void *p){(void)p;return abort_after&&writes>=abort_after;}
int main(void)
{
    unsigned char pixels[24]={0};
    static unsigned char packet[USB_EP_BUFFER_MAX_SIZE] __attribute__((aligned(USB_EP_BUFFER_ALIGN)));
    struct exo_fb_view v={pixels,sizeof pixels,8,2,3,EXO_FB_XRGB8888_LE};
    size_t cap=EXO_REMOTE_HEADER+EXO_FB_META+8;
    assert(exo_edci_snapshot(&v,1,packet,cap,1,2,0,1,cancel,0)==-1&&!inits);
    assert(exo_edci_snapshot(&v,1,packet,cap,1,2,1,0,cancel,0)==-1&&!inits);
    assert(exo_edci_snapshot(&v,1,packet,cap-1,1,2,1,1,cancel,0)==-1&&!inits);
    assert(!exo_edci_snapshot(&v,1,packet,cap,1,2,1,1,cancel,0));
    assert(inits==1&&enums==1&&ends==1&&writes==3);
    fail_init=1;assert(exo_edci_snapshot(&v,1,packet,cap,1,2,1,1,cancel,0)==-1);
    assert(inits==2&&enums==1&&ends==2&&writes==3);fail_init=0;
    fail_enum=1;assert(exo_edci_snapshot(&v,1,packet,cap,1,2,1,1,cancel,0)==-1);
    assert(inits==3&&enums==2&&ends==3&&writes==3);fail_enum=0;
    fail_write=1;assert(exo_edci_snapshot(&v,1,packet,cap,1,2,1,1,cancel,0)==-1);
    assert(ends==4&&writes==4);fail_write=0;
    abort_after=5;assert(exo_edci_snapshot(&v,1,packet,cap,1,2,1,1,cancel,0)==-1);
    assert(ends==5&&writes==5);
    abort_after=0;fail_control=1;
    assert(exo_edci_snapshot(&v,1,packet,cap,1,2,1,1,cancel,0)==-1);
    assert(ends==6&&writes==5);fail_control=0;
    is_suspended=1;
    assert(exo_edci_snapshot(&v,1,packet,cap,1,2,1,1,cancel,0)==-1);
    assert(ends==7&&writes==5);
    puts("EDCI snapshot lifecycle PASS");return 0;
}
