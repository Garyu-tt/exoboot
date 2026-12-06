/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/remote/usb_descriptor.h"
static unsigned le(const uint8_t *p){return p[0]|((unsigned)p[1]<<8);}
static void check(const uint8_t *p,int high,int other)
{
    assert(p[0]==9&&p[1]==(other?7:2)&&le(p+2)==32);
    assert(p[4]==1&&p[5]==1&&p[9]==9&&p[10]==4);
    assert(p[13]==2&&p[14]==0xff&&p[16]==1);
    assert(p[18]==7&&p[19]==5&&p[20]==0x81&&p[21]==2);
    assert(p[25]==7&&p[26]==5&&p[27]==1&&p[28]==2);
    assert(le(p+22)==(high?512:64)&&le(p+29)==(high?512:64));
}
int main(void)
{
    struct exo_usb_descriptors d;
    memset(&d,0xa5,sizeof d);
    assert(exo_usb_describe(&d,0,2,1)==-1&&d.device[0]==0xa5);
    assert(exo_usb_describe(&d,1,0xffff,1)==-1);
    assert(exo_usb_describe(&d,1,2,2)==-1);
    /* Synthetic identifiers used only in host tests, never on USB. */
    for(int high=0;high<2;high++){
        assert(!exo_usb_describe(&d,0x1234,0x5678,high));
        assert(d.device[0]==18&&d.device[1]==1&&le(d.device+2)==0x0200);
        assert(le(d.device+8)==0x1234&&le(d.device+10)==0x5678);
        assert(d.device[14]==0&&d.device[15]==0&&d.device[16]==0);
        assert(d.qualifier[0]==10&&d.qualifier[1]==6&&d.qualifier[8]==1);
        check(d.config,high,0);check(d.other,!high,1);
    }
    puts("EXR USB descriptor prototype PASS");return 0;
}
