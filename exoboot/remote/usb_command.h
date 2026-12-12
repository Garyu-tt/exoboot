/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_USB_COMMAND_H
#define EXO_USB_COMMAND_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
/* Fixed-size USB request/response. Explicit byte encoding; no native ABI. */
#define EXO_CMD_SIZE 32u
#define EXO_CMD_MAGIC 0x31434f45u /* EOC1 */
#define EXO_CMD_VERSION 1u
enum exo_command { EXO_PING=1, EXO_STATUS=2, EXO_EXIT=3, EXO_RELOAD=4,
                   EXO_REBOOT=5, EXO_POWEROFF=6, EXO_STAGE_BEGIN=7, EXO_STAGE_DATA=8, EXO_STAGE_FINISH=9, EXO_STAGE_ABORT=10, EXO_PROBE=11, EXO_MAILBOX=12 };
enum exo_command_status { EXO_OK=0, EXO_BAD_FRAME=1, EXO_BAD_SEQUENCE=2,
                          EXO_BAD_COMMAND=3, EXO_BAD_ARGUMENT=4, EXO_BUSY=5, EXO_IO=6, EXO_HASH=7 };
static inline uint32_t exo_cmd_get(const uint8_t *p) {
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
static inline void exo_cmd_put(uint8_t *p,uint32_t v) {
    for(unsigned i=0;i<4;i++) p[i]=(uint8_t)(v>>(i*8));
}
static inline uint32_t exo_cmd_crc(const uint8_t *p,size_t n) {
    uint32_t c=~0u;
    while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u & (0u-(c&1u)));}
    return ~c;
}
static inline void exo_cmd_frame(uint8_t *p,uint32_t seq,uint32_t op,uint32_t status,
                                uint32_t a,uint32_t b) {
    memset(p,0,EXO_CMD_SIZE);
    exo_cmd_put(p,EXO_CMD_MAGIC);exo_cmd_put(p+4,EXO_CMD_VERSION);
    exo_cmd_put(p+8,seq);exo_cmd_put(p+12,op);exo_cmd_put(p+16,status);
    exo_cmd_put(p+20,a);exo_cmd_put(p+24,b);exo_cmd_put(p+28,exo_cmd_crc(p,28));
}
static inline unsigned exo_cmd_check(const uint8_t *p,size_t n,uint32_t seq) {
    if(n!=EXO_CMD_SIZE||exo_cmd_get(p)!=EXO_CMD_MAGIC||
       exo_cmd_get(p+4)!=EXO_CMD_VERSION||exo_cmd_get(p+28)!=exo_cmd_crc(p,28))
        return EXO_BAD_FRAME;
    if(!seq||exo_cmd_get(p+8)!=seq)return EXO_BAD_SEQUENCE;
    if(exo_cmd_get(p+16))return EXO_BAD_ARGUMENT;
    uint32_t op=exo_cmd_get(p+12);
    if(op<EXO_PING||op>EXO_MAILBOX)return EXO_BAD_COMMAND;
    if(op==EXO_MAILBOX)return exo_cmd_get(p+24)?EXO_BAD_ARGUMENT:EXO_OK;
    if(op!=EXO_STAGE_BEGIN&&op!=EXO_STAGE_DATA&&(exo_cmd_get(p+20)||exo_cmd_get(p+24)))return EXO_BAD_ARGUMENT;
    return EXO_OK;
}
#endif
