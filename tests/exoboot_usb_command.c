/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/remote/usb_command.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 uint8_t p[32],q[32];
 unsigned n=0;
 for(unsigned op=1;op<=12;op++){
  exo_cmd_frame(p,1,op,0,0,0);
  assert(exo_cmd_check(p,32,1)==0);n++;
  for(unsigned i=0;i<32;i++){memcpy(q,p,32);q[i]^=1;assert(exo_cmd_check(q,32,1)!=0);n++;}
  for(unsigned i=0;i<32;i++){assert(exo_cmd_check(p,i,1)!=0);n++;}
  assert(exo_cmd_check(p,32,2)==EXO_BAD_SEQUENCE);n++;
 }
 exo_cmd_frame(p,1,EXO_REBOOT,0,1,0);assert(exo_cmd_check(p,32,1)==EXO_BAD_ARGUMENT);n++;
 exo_cmd_frame(p,1,EXO_STAGE_BEGIN,0,1,4096);assert(exo_cmd_check(p,32,1)==0);n++;
 exo_cmd_frame(p,1,999,0,0,0);assert(exo_cmd_check(p,32,1)==EXO_BAD_COMMAND);n++;
 exo_cmd_frame(p,1,EXO_PING,1,0,0);assert(exo_cmd_check(p,32,1)==EXO_BAD_ARGUMENT);n++;
 assert(exo_cmd_crc((const uint8_t*)"123456789",9)==0xcbf43926u);n++;
 printf("EXR protocol: %u checks PASS\n",n);
}
