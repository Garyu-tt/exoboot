/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_EAPOL_H
#define EXO_WLAN_EAPOL_H
#include <stddef.h>
#include <stdint.h>
#define WE_HEAD 14u
#define WE_LIMIT 1514u
struct we_view {const uint8_t *data;size_t size;};
/* Restricted Ethernet II envelope for WPA2 EAPOL-Key. Serialized
 * local buffers, distinct unicast endpoints, no VLAN/FCS or padding.
 * Not a proof of radio provenance or link authentication. */
int we_encode(uint8_t *out,size_t capacity,const uint8_t dst[6],
    const uint8_t src[6],const uint8_t *data,size_t n,size_t *written);
int we_decode(const uint8_t *frame,size_t n,const uint8_t dst[6],
    const uint8_t src[6],struct we_view *out);
#endif
