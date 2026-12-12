/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MEAPI_DELTA_H
#define MEAPI_DELTA_H
#include "meapi_screen_pack.h"
#define MD_BLOCK 4096u
#define MD_MAGIC 0x31544c44u /* DLT1 */
#define MD_MAGIC2 0x32544c44u /* DLT2 */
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
/* DLT2: index + stored length + block, equal lengths mean raw. Reuse
 * caller-owned LZ4 state and bound all writes by the output capacity.
 * If output does not beat raw frame size, caller sends a keyframe. */
static inline size_t md_pack2(const uint8_t *base,const uint8_t *frame,
        uint8_t *dst,size_t cap,void *state,msp_compress compress){
    if(!base||!frame||!dst||!state||!compress||cap<8)return 0;
    size_t used=8;uint32_t count=0;
    for(size_t off=0;off<MS_SIZE;off+=MD_BLOCK){
        size_t n=MS_SIZE-off;if(n>MD_BLOCK)n=MD_BLOCK;
        if(!memcmp(base+off,frame+off,n))continue;
        if(cap-used<=8)return 0;
        size_t room=cap-used-8;
        if(room>n-1)room=n-1;
        int z=compress(state,(const char *)frame+off,(char *)dst+used+8,
                       (int)n,(int)room,1);
        size_t stored;
        if(z>0&&(size_t)z<=room)stored=(size_t)z;
        else {
            if(cap-used-8<n)return 0;
            memcpy(dst+used+8,frame+off,n);stored=n;
        }
        exo_cmd_put(dst+used,(uint32_t)(off/MD_BLOCK));
        exo_cmd_put(dst+used+4,(uint32_t)stored);
        used+=8+stored;count++;
        if(used>=MS_SIZE)return 0;
    }
    exo_cmd_put(dst,MD_MAGIC2);exo_cmd_put(dst+4,count);return used;
}
#endif
