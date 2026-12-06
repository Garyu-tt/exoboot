/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_USB_DESCRIPTOR_H
#define EXO_USB_DESCRIPTOR_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
/* USB 2.0 descriptor prototype only. Caller must supply an authorized
 * VID/PID; this function does not allocate identifiers or enumerate.
 * Two bulk endpoints match BDK's EP1 layout. OUT has no consumer in R07. */
#define EXO_USB_DEVICE_BYTES 18u
#define EXO_USB_CONFIG_BYTES 32u
#define EXO_USB_QUALIFIER_BYTES 10u
struct exo_usb_descriptors {
    uint8_t device[EXO_USB_DEVICE_BYTES];
    uint8_t config[EXO_USB_CONFIG_BYTES];
    uint8_t other[EXO_USB_CONFIG_BYTES];
    uint8_t qualifier[EXO_USB_QUALIFIER_BYTES];
};
static inline void exo_usb_le16(uint8_t *p,uint16_t v)
{p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
static inline void exo_usb_config(uint8_t *p,int high,int other)
{
    static const uint8_t base[EXO_USB_CONFIG_BYTES]={
        9,2,32,0,1,1,0,0xc0,16,
        9,4,0,0,2,0xff,0,1,0,
        7,5,0x81,2,0,0,0,
        7,5,0x01,2,0,0,0
    };
    memcpy(p,base,sizeof base);
    if(other)p[1]=7;
    exo_usb_le16(p+22,high?512:64);
    exo_usb_le16(p+29,high?512:64);
}
static inline int exo_usb_describe(struct exo_usb_descriptors *out,
    uint16_t vid,uint16_t pid,int high_speed)
{
    if(!out||!vid||!pid||vid==0xffff||pid==0xffff||
       (high_speed!=0&&high_speed!=1))return -1;
    static const uint8_t dev[]={18,1,0,2,0,0,0,64,0,0,0,0,0,1,0,0,0,1};
    static const uint8_t qual[]={10,6,0,2,0,0,0,64,1,0};
    struct exo_usb_descriptors d;
    memcpy(d.device,dev,sizeof dev);
    memcpy(d.qualifier,qual,sizeof qual);
    exo_usb_le16(d.device+8,vid);exo_usb_le16(d.device+10,pid);
    exo_usb_config(d.config,high_speed,0);
    exo_usb_config(d.other,!high_speed,1);
    *out=d;return 0;
}
#endif
