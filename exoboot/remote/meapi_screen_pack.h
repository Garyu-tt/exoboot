/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MEAPI_SCREEN_PACK_H
#define MEAPI_SCREEN_PACK_H
#include "meapi_screen.h"
enum { MSP_BLOCK=65536 };
typedef int (*msp_compress)(void*,const char*,char*,int,int,int);
/* Stream: consecutive LE32 raw/stored sizes then bytes. Equal sizes mean
 * uncompressed block. Never return a stream as large as the raw snapshot. */
static inline size_t msp_pack(const uint8_t *src,uint8_t *dst,size_t cap,
                              void *state,msp_compress compress){
    size_t used=0;
    if(!src||!dst||!state||!compress||cap<MS_SIZE)return 0;
    for(size_t off=0;off<MS_SIZE;){
        size_t raw=MS_SIZE-off;if(raw>MSP_BLOCK)raw=MSP_BLOCK;
        if(cap-used<8+raw)return 0;
        int n=compress(state,(const char*)src+off,(char*)dst+used+8,
                       (int)raw,(int)raw-1,1);
        if(n<=0||(size_t)n>=raw){memcpy(dst+used+8,src+off,raw);n=(int)raw;}
        exo_cmd_put(dst+used,(uint32_t)raw);
        exo_cmd_put(dst+used+4,(uint32_t)n);
        used+=8+(size_t)n;off+=raw;
    }
    return used<MS_SIZE?used:0;
}
#endif
