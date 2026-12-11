/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_SKRILLEX_R228_PROFILE13_PLATFORM_OWNERSHIP_H
#define EXOBOOT_SKRILLEX_R228_PROFILE13_PLATFORM_OWNERSHIP_H

#include <storage/emmc.h>
#include <storage/ramdisk.h>
#include <storage/sd.h>

#include "skrillex_r228_profile13_live_layout.h"

/* Kept local to avoid pulling the USB wire-protocol enums into pure policy
 * builds; these declarations exactly match bdk/usb/usbd.h. */
bool usb_device_dma_is_quiesced(void);
bool usb_device_gadget_ums_is_active(void);

/*
 * Hardware-facing ownership adapter for a future profile-13 launcher.
 *
 * The layout validator deliberately remains platform-pure.  This adapter
 * prevents a launcher from turning storage_dma_quiesced into a hand-written
 * true value: the observed prepare path derives it from the real RAM-disk,
 * SD, eMMC and USB-device predicates.  It still does not establish physical
 * span ownership, chainloader inactivity or immutable ISO media.
 */
enum skr_r228_profile13_platform_quiesce_result {
	SKR_R228_PROFILE13_PLATFORM_QUIESCED = 0,
	SKR_R228_PROFILE13_PLATFORM_INVALID_ARGUMENT,
	SKR_R228_PROFILE13_PLATFORM_USB_BUSY,
	SKR_R228_PROFILE13_PLATFORM_RAM_DISK_BUSY,
	SKR_R228_PROFILE13_PLATFORM_SD_BUSY,
	SKR_R228_PROFILE13_PLATFORM_EMMC_BUSY
};

struct skr_r228_profile13_platform_ownership_ops {
	int (*ram_disk_deinit)(void);
	bool (*ram_disk_is_active)(void);
	int (*sd_end_checked)(void);
	bool (*sd_is_quiesced)(void);
	int (*emmc_end_checked)(void);
	bool (*emmc_is_quiesced)(void);
	bool (*usb_gadget_ums_is_active)(void);
	bool (*usb_dma_is_quiesced)(void);
};

static inline int skr_r228_profile13_platform_ops_valid(
	const struct skr_r228_profile13_platform_ownership_ops *ops)
{
	return ops && ops->ram_disk_deinit && ops->ram_disk_is_active &&
		ops->sd_end_checked && ops->sd_is_quiesced &&
		ops->emmc_end_checked && ops->emmc_is_quiesced &&
		ops->usb_gadget_ums_is_active && ops->usb_dma_is_quiesced;
}

static inline int skr_r228_profile13_platform_storage_is_quiesced_with_ops(
	const struct skr_r228_profile13_platform_ownership_ops *ops)
{
	return skr_r228_profile13_platform_ops_valid(ops) &&
		!ops->ram_disk_is_active() && ops->sd_is_quiesced() &&
		ops->emmc_is_quiesced() &&
		!ops->usb_gadget_ums_is_active() &&
		ops->usb_dma_is_quiesced();
}

/*
 * Do not tear storage down underneath an active USB mass-storage gadget.
 * Every successful destructive step is followed by its observable predicate,
 * then the complete aggregate is checked again after all steps.  A failed or
 * partial teardown therefore never produces an idle attestation.
 */
static inline enum skr_r228_profile13_platform_quiesce_result
skr_r228_profile13_platform_quiesce_with_ops(
	const struct skr_r228_profile13_platform_ownership_ops *ops)
{
	if (!skr_r228_profile13_platform_ops_valid(ops))
		return SKR_R228_PROFILE13_PLATFORM_INVALID_ARGUMENT;
	if (ops->usb_gadget_ums_is_active() || !ops->usb_dma_is_quiesced())
		return SKR_R228_PROFILE13_PLATFORM_USB_BUSY;
	if (ops->ram_disk_deinit() || ops->ram_disk_is_active())
		return SKR_R228_PROFILE13_PLATFORM_RAM_DISK_BUSY;
	if (ops->sd_end_checked() || !ops->sd_is_quiesced())
		return SKR_R228_PROFILE13_PLATFORM_SD_BUSY;
	if (ops->emmc_end_checked() || !ops->emmc_is_quiesced())
		return SKR_R228_PROFILE13_PLATFORM_EMMC_BUSY;
	if (ops->usb_gadget_ums_is_active() || !ops->usb_dma_is_quiesced())
		return SKR_R228_PROFILE13_PLATFORM_USB_BUSY;
	if (ops->ram_disk_is_active())
		return SKR_R228_PROFILE13_PLATFORM_RAM_DISK_BUSY;
	if (!ops->sd_is_quiesced())
		return SKR_R228_PROFILE13_PLATFORM_SD_BUSY;
	if (!ops->emmc_is_quiesced())
		return SKR_R228_PROFILE13_PLATFORM_EMMC_BUSY;

	return SKR_R228_PROFILE13_PLATFORM_QUIESCED;
}

static inline struct skr_r228_profile13_platform_ownership_ops
skr_r228_profile13_platform_current_ops(void)
{
	const struct skr_r228_profile13_platform_ownership_ops ops = {
		.ram_disk_deinit = ram_disk_deinit,
		.ram_disk_is_active = ram_disk_is_active,
		.sd_end_checked = sd_end_checked,
		.sd_is_quiesced = sd_is_quiesced,
		.emmc_end_checked = emmc_end_checked,
		.emmc_is_quiesced = emmc_is_quiesced,
		.usb_gadget_ums_is_active = usb_device_gadget_ums_is_active,
		.usb_dma_is_quiesced = usb_device_dma_is_quiesced,
	};

	return ops;
}

static inline int skr_r228_profile13_platform_storage_is_quiesced(void)
{
	const struct skr_r228_profile13_platform_ownership_ops ops =
		skr_r228_profile13_platform_current_ops();

	return skr_r228_profile13_platform_storage_is_quiesced_with_ops(&ops);
}

static inline enum skr_r228_profile13_platform_quiesce_result
skr_r228_profile13_platform_quiesce(void)
{
	const struct skr_r228_profile13_platform_ownership_ops ops =
		skr_r228_profile13_platform_current_ops();

	return skr_r228_profile13_platform_quiesce_with_ops(&ops);
}

/*
 * Copy the inputs so the caller cannot spoof storage_dma_quiesced and so a
 * failed observation cannot modify the caller's contract.  All other lease
 * attestations retain their documented caller responsibility.
 */
static inline enum skr_r228_profile13_layout_result
skr_r228_profile13_live_prepare_observed_with_ops(
	const struct skr_r228_profile13_live_layout_inputs *inputs,
	volatile uint32_t *mailbox, size_t mailbox_words,
	const struct skr_r228_profile13_platform_ownership_ops *ops)
{
	struct skr_r228_profile13_live_layout_inputs observed;

	if (!inputs)
		return SKR_R228_PROFILE13_LAYOUT_INVALID_ARGUMENT;
	observed = *inputs;
	observed.storage_dma_quiesced =
		skr_r228_profile13_platform_storage_is_quiesced_with_ops(ops) ?
		1u : 0u;
	return skr_r228_profile13_live_prepare(&observed, mailbox, mailbox_words);
}

static inline enum skr_r228_profile13_layout_result
skr_r228_profile13_live_prepare_observed(
	const struct skr_r228_profile13_live_layout_inputs *inputs,
	volatile uint32_t *mailbox, size_t mailbox_words)
{
	const struct skr_r228_profile13_platform_ownership_ops ops =
		skr_r228_profile13_platform_current_ops();

	return skr_r228_profile13_live_prepare_observed_with_ops(
		inputs, mailbox, mailbox_words, &ops);
}

#endif
