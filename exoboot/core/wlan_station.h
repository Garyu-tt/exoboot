/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_STATION_H
#define EXO_WLAN_STATION_H
#include <stdint.h>
#include <stddef.h>
struct wpa_sm;
struct wpa_sm_ctx;
/* Restricted upstream WPA2/CCMP client configuration. Caller supplies
 * already authenticated configuration and qualified serialized callbacks.
 * ctx is copied; callback context itself remains caller-owned. No actual radio/key provider here.
 * Output association IE is committed only after complete setup. */
int wst_rsn_supported(const uint8_t *ie,size_t n);
struct wpa_sm *wst_open(const struct wpa_sm_ctx *ctx,
    const uint8_t *ssid,size_t ssid_len,const uint8_t own[6],
    const uint8_t *rsn,size_t rsn_len,uint8_t *assoc,size_t *assoc_len);
void wst_close(struct wpa_sm *sm);
#endif
