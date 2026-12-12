/* SPDX-License-Identifier: GPL-2.0-only */
#include "wlan_eapol.h"
#include <string.h>
static int mac(const uint8_t *m)
{
    if(!m||(m[0]&1))return 0;
    unsigned any=0;for(unsigned i=0;i<6;i++)any|=m[i];
    return any!=0;
}
static int endpoints(const uint8_t *a,const uint8_t *b)
{return mac(a)&&mac(b)&&memcmp(a,b,6)!=0;}
static int payload(const uint8_t *p,size_t n)
{
    return p&&n>=4&&n<=WE_LIMIT-WE_HEAD&&
        (p[0]==1||p[0]==2)&&p[1]==3&&
        ((size_t)p[2]*256+p[3])==n-4;
}
int we_encode(uint8_t *out,size_t capacity,const uint8_t dst[6],
    const uint8_t src[6],const uint8_t *data,size_t n,size_t *written)
{
    if(!out||!written||!endpoints(dst,src)||!payload(data,n)||
       capacity<WE_HEAD+n)return 0;
    /* Move payload first; in-place encapsulation is permitted.
     * Endpoint arrays and written must be separate from output. */
    memmove(out+WE_HEAD,data,n);
    memcpy(out,dst,6);memcpy(out+6,src,6);
    out[12]=0x88;out[13]=0x8e;*written=WE_HEAD+n;return 1;
}
int we_decode(const uint8_t *f,size_t n,const uint8_t dst[6],
    const uint8_t src[6],struct we_view *out)
{
    if(!f||!out||n<WE_HEAD+4||n>WE_LIMIT||!endpoints(dst,src)||
       memcmp(f,dst,6)||memcmp(f+6,src,6)||f[12]!=0x88||f[13]!=0x8e||
       !payload(f+WE_HEAD,n-WE_HEAD))return 0;
    *out=(struct we_view){f+WE_HEAD,n-WE_HEAD};return 1;
}
