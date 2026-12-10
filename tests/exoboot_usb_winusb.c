/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "../exoboot/remote/usb_winusb.h"
static unsigned le(const uint8_t *p,unsigned n){unsigned v=0;for(unsigned i=0;i<n;i++)v|=(unsigned)p[i]<<(8*i);return v;}
int main(void){
 assert(sizeof exo_winusb_os==18 && exo_winusb_os[0]==18 && exo_winusb_os[16]==0x99);
 assert(sizeof exo_winusb_cid==40 && le(exo_winusb_cid,4)==40);
 assert(exo_winusb_cid[8]==1 && exo_winusb_cid[16]==0 && exo_winusb_cid[17]==1);
 assert(!memcmp(exo_winusb_cid+18,"WINUSB\0\0",8));
 assert(le(exo_winusb_prop,4)==sizeof exo_winusb_prop && le(exo_winusb_prop+10,4)==sizeof exo_winusb_prop-10);
 assert(le(exo_winusb_prop+14,4)==7);
 unsigned name=le(exo_winusb_prop+18,2), offset=20+name;
 assert(name==42 && le(exo_winusb_prop+offset,4)==80);
 assert(offset+4+80==sizeof exo_winusb_prop);
 assert(!memcmp(exo_winusb_prop+sizeof exo_winusb_prop-4,"\0\0\0\0",4));
 assert(exo_winusb_lang[0]==sizeof exo_winusb_lang && exo_winusb_product[0]==sizeof exo_winusb_product);
 puts("EXR WinUSB descriptor validation PASS");
}
