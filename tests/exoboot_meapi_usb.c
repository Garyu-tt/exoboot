/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bdk/usb/usb_session.h"
struct fixture { struct exo_usb_session s; unsigned calls; int fail; };
static void suspend_discovery(void *ctx){
    struct fixture *f=ctx;
    ++f->calls;
    if(f->fail)return;
    assert(f->s.owner==EXO_USB_PASSIVE);
    assert(exo_usb_stopping(&f->s,EXO_USB_PASSIVE));
    assert(exo_usb_release(&f->s,EXO_USB_PASSIVE));
}
int main(void){
    struct fixture f={0};
    unsigned n=0;
    const enum exo_usb_owner owners[]={EXO_USB_UMS,EXO_USB_HID,EXO_USB_REMOTE};
    for(unsigned cycle=0;cycle<1000;cycle++){
        enum exo_usb_owner o=owners[cycle%3];
        assert(exo_usb_request(&f.s,EXO_USB_PASSIVE,suspend_discovery,&f));++n;
        if(cycle&1)assert(exo_usb_running(&f.s,EXO_USB_PASSIVE));
        unsigned before=f.calls;
        assert(!exo_usb_request(&f.s,EXO_USB_NONE,suspend_discovery,&f));++n;
        assert(!exo_usb_request(&f.s,EXO_USB_PASSIVE,suspend_discovery,&f));++n;
        assert(f.calls==before);
        f.fail=1;
        assert(!exo_usb_request(&f.s,o,suspend_discovery,&f));++n;
        assert(f.s.owner==EXO_USB_PASSIVE&&f.calls==before+1);
        f.fail=0;
        assert(exo_usb_request(&f.s,o,suspend_discovery,&f));++n;
        assert(f.s.owner==o&&f.s.phase==EXO_USB_STARTING&&f.calls==before+2);
        for(unsigned j=0;j<3;j++){
            assert(!exo_usb_request(&f.s,owners[j],suspend_discovery,&f));++n;
        }
        assert(!exo_usb_request(&f.s,EXO_USB_PASSIVE,suspend_discovery,&f));++n;
        assert(f.calls==before+2);
        assert(exo_usb_running(&f.s,o));++n;
        assert(exo_usb_stopping(&f.s,o));++n;
        assert(!exo_usb_request(&f.s,EXO_USB_PASSIVE,suspend_discovery,&f));++n;
        assert(exo_usb_release(&f.s,o));++n;
        assert(f.s.owner==EXO_USB_NONE&&f.s.phase==EXO_USB_IDLE);
    }
    printf("MEAPI USB arbitration: %u checks PASS\n",n);
}
