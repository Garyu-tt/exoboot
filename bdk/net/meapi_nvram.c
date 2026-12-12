/* SPDX-License-Identifier: GPL-2.0-only */
#include "meapi_nvram.h"
#include <string.h>

static unsigned le16(const uint8_t *p)
{
    return p[0]|((unsigned)p[1]<<8);
}
static int keychar(uint8_t c)
{
    return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||
           (c>='0'&&c<='9')||c=='_'||c=='-'||c=='.';
}
int fn_inspect(const uint8_t *data,size_t size,struct fn_info *out)
{
    if(!data||!out||size<8||size>FN_MAX_BYTES||(size&3))return 0;
    size_t body=size-4;
    unsigned words=le16(data+body);
    if(words!=body/4||le16(data+body+2)!=(words^0xffffu))return 0;
    size_t at=0;
    unsigned count=0;
    while(at<body&&data[at]){
        size_t start=at;
        while(at<body&&keychar(data[at]))at++;
        size_t keylen=at-start;
        if(!keylen||keylen>FN_MAX_KEY||at==body||data[at]!='=')return 0;
        /* Reject duplicates instead of allowing ambiguous board settings. */
        for(size_t old=0;old<start;){
            size_t end=old;
            while(end<start&&data[end]!='=')end++;
            if(end-old==keylen&&!memcmp(data+old,data+start,keylen))return 0;
            while(old<start&&data[old])old++;
            old++;
        }
        at++;
        size_t val=at;
        while(at<body&&data[at]){
            if(data[at]<32||data[at]>126)return 0;
            at++;
        }
        if(at==body||at==val||at-val>FN_MAX_VALUE||++count>FN_MAX_KEYS)return 0;
        at++;
    }
    /* One extra NUL and at most three alignment bytes. */
    if(!count||at==body||body-at>4)return 0;
    while(at<body)if(data[at++])return 0;
    *out=(struct fn_info){(uint32_t)size,count};
    return 1;
}
