/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MEAPI_DELTA_H
#define MEAPI_DELTA_H
#include "meapi_screen.h"
#define MD_BLOCK 4096u
#define MD_MAGIC 0x31544c44u /* DLT1 */
#define MD_KEY 0x3159454bu /* KEY1 */
static inline size_t md_pack(const uint8_t *base,const uint8_t *frame,uint8_t *dst,size_t cap){
    if(!base||!frame||!dst||cap<8)return 0;
    size_t used=8;uint32_t count=0;
    for(size_t off=0;off<MS_SIZE;off+=MD_BLOCK){
        size_t n=MS_SIZE-off;if(n>MD_BLOCK)n=MD_BLOCK;
        if(!memcmp(base+off,frame+off,n))continue;
        if(cap-used<4+n||used+4+n>=MS_SIZE)return 0;
        exo_cmd_put(dst+used,(uint32_t)(off/MD_BLOCK));
        memcpy(dst+used+4,frame+off,n);used+=4+n;count++;
    }
    exo_cmd_put(dst,MD_MAGIC);exo_cmd_put(dst+4,count);return used;
}
#endif
