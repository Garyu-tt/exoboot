/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_FULLMAC_EVENT_H
#define EXO_MEAPI_FULLMAC_EVENT_H
#include "meapi_fullmac.h"
#include <string.h>
/* Wire layout cross-checked against Linux v6.12 brcmfmac/fweh.h and
 * Windows-for-Switch-Drivers a9b8428e bcm.c SwWifiEvent. Offline immutable
 * firmware-event buffers only, never arbitrary Ethernet ingress or DMA.
 * The transport must independently establish provenance and event identity. */
#define FE_HEADER 72u
#define FE_MAX (FE_HEADER+FM_ESCAN_HEADER+NW_MAX_AP*FM_BSS_MAX+2u)
enum fe_kind { FE_OTHER,FE_SCAN,FE_LINK_UP,FE_LINK_DOWN,FE_JOIN_FAILED };
struct fe_event {
    enum fe_kind kind;
    uint32_t type,status,reason;
    uint16_t flags;
    uint8_t peer[6],ifidx,bsscfg;
    const uint8_t *data;
    size_t size;
};
static inline unsigned fe_be16(const uint8_t *p){return (unsigned)p[0]<<8|p[1];}
static inline uint32_t fe_be32(const uint8_t *p)
{return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static inline unsigned fe_le16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static inline uint32_t fe_le32(const uint8_t *p)
{return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static inline int fe_decode(const uint8_t *f,size_t n,struct fe_event *out)
{
    if(!f||!out||n<FE_HEADER||n>FE_MAX||fe_be16(f+12)!=0x886c||
       fe_be16(f+14)!=32769||f[18]!=0||memcmp(f+19,"\x00\x10\x18",3)||
       fe_be16(f+22)!=1||fe_be16(f+24)!=2)return 0;
    uint32_t bytes=fe_be32(f+44);
    if(bytes>n-FE_HEADER||n-FE_HEADER-bytes>2)return 0;
    for(size_t i=FE_HEADER+bytes;i<n;i++)if(f[i])return 0;
    /* Vendor header length is not used for bounds: its exact convention
     * needs capture qualification. Datalen and actual buffer are bounded. */
    struct fe_event e={.type=fe_be32(f+28),.status=fe_be32(f+32),
        .reason=fe_be32(f+36),.flags=fe_be16(f+26),.ifidx=f[70],
        .bsscfg=f[71],.data=f+FE_HEADER,.size=bytes};
    memcpy(e.peer,f+48,6);
    switch(e.type){
    case 69:e.kind=FE_SCAN;break;
    case 16:e.kind=e.flags&1?(e.status==0?FE_LINK_UP:FE_OTHER):FE_LINK_DOWN;break;
    case 5:case 6:case 11:case 12:e.kind=FE_LINK_DOWN;break;
    case 0:case 3:case 7:case 9:
        if(e.status!=0&&e.status!=6&&e.status!=7)e.kind=FE_JOIN_FAILED;
        break;
    default:break;
    }
    *out=e;return 1;
}
/* Caller supplies the active scan identity independently of the frame.
 * Empty terminal event is accepted only with that trusted binding.
 * Nonempty terminal event must carry the matching zero-count header. */
static inline int fe_scan(const struct fe_event *e,uint32_t version,uint16_t sync,
    enum fm_escan_event *kind,const uint8_t **data,size_t *size)
{
    if(!e||e->kind!=FE_SCAN||!kind||!data||!size)return 0;
    if(e->status==8){
        if(!e->data||e->size<FM_ESCAN_HEADER||
           fe_le16(e->data+8)!=sync||fe_le32(e->data+4)!=version)return 0;
        *kind=FM_ESCAN_PARTIAL;*data=e->data;*size=e->size;return 1;
    }
    if(e->size&&(!e->data||e->size!=FM_ESCAN_HEADER||
       fe_le32(e->data)!=e->size||fe_le32(e->data+4)!=version||
       fe_le16(e->data+8)!=sync||fe_le16(e->data+10)))return 0;
    *kind=e->status==0?FM_ESCAN_SUCCESS:FM_ESCAN_ABORT;
    *data=NULL;*size=0;return 1;
}
#endif
