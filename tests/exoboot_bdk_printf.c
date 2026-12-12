/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "../bdk/utils/sprintf.h"
static void via_v(char *out,const char *fmt,...)
{
    va_list ap;va_start(ap,fmt);s_vprintf(out,fmt,ap);va_end(ap);
}
int main(void)
{
    char buf[400],expected[400];
    s_printf(buf,"%02u",7u);
    assert(!strcmp(buf,"07"));
    const uint32_t values[]={0,1,9,10,99,100,65535,2147483647u,2147483648u,UINT32_MAX};
    for(unsigned i=0;i<sizeof(values)/sizeof(values[0]);i++){
        uint32_t n=values[i];
        snprintf(expected,sizeof expected,"%010u/%u/%s",n,n,"tail");
        s_printf(buf,"%010u/%u/%s",n,n,"tail");
        assert(!strcmp(buf,expected));
        via_v(buf,"%010u/%u/%s",n,n,"tail");
        assert(!strcmp(buf,expected));
    }
    s_printf(buf,"SoC %u, power %s, clocks PEX/AFI %u/%u, resets 0x%02X. PHY: %s. %s. %s.",
        1u,"on",1u,1u,0u,"ready","board","PLL");
    assert(!strcmp(buf,"SoC 1, power on, clocks PEX/AFI 1/1, resets 0x00. PHY: ready. board. PLL."));
    s_printf(buf,"%d %d %X", -1, INT32_MIN, UINT32_MAX);
    assert(!strcmp(buf,"-1 -2147483648 FFFFFFFF"));
    puts("BDK formatter: unsigned decimal, padding, mixed varargs, signed boundary PASS");
}
