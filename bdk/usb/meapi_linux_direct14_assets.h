/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MEAPI_LINUX_DIRECT14_ASSETS_H
#define MEAPI_LINUX_DIRECT14_ASSETS_H

#include <stddef.h>
#include <utils/types.h>

void exo_usb_linux_direct14_assets_set_gate(bool (*can_stage)(void));
void exo_usb_linux_direct14_assets_drop(void);
bool exo_usb_linux_direct14_assets_idle(void);
bool exo_usb_linux_direct14_assets_ready(void);

size_t exo_usb_linux_direct14_asset_status(u32 asset_id, u8 *out,
    size_t capacity);
unsigned exo_usb_linux_direct14_asset_begin(u32 asset_id, u32 *receipt,
    u32 *size);
unsigned exo_usb_linux_direct14_asset_data(u32 offset, const u8 *data,
    size_t bytes, u32 *received, u32 *size);
unsigned exo_usb_linux_direct14_asset_finish(u32 asset_id, u32 *receipt,
    u32 *size);
unsigned exo_usb_linux_direct14_asset_abort(u32 *previous_asset);

#endif
