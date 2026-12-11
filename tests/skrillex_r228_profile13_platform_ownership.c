/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../bootloader/skrillex_r228_profile13_platform_ownership.h"

static bool ram_active;
static bool sd_idle;
static bool emmc_idle;
static bool usb_ums_active;
static bool usb_idle;
static int ram_end_result;
static int sd_end_result;
static int emmc_end_result;
static unsigned ram_end_calls;
static unsigned sd_end_calls;
static unsigned emmc_end_calls;
static bool ram_stays_active;
static bool sd_stays_active;
static bool emmc_stays_active;
static bool usb_reactivates_after_emmc;

int ram_disk_deinit(void)
{
	ram_end_calls++;
	if (!ram_end_result && !ram_stays_active)
		ram_active = false;
	return ram_end_result;
}

bool ram_disk_is_active(void)
{
	return ram_active;
}

int sd_end_checked(void)
{
	sd_end_calls++;
	if (!sd_end_result && !sd_stays_active)
		sd_idle = true;
	return sd_end_result;
}

bool sd_is_quiesced(void)
{
	return sd_idle;
}

int emmc_end_checked(void)
{
	emmc_end_calls++;
	if (!emmc_end_result && !emmc_stays_active)
		emmc_idle = true;
	if (usb_reactivates_after_emmc)
		usb_idle = false;
	return emmc_end_result;
}

bool emmc_is_quiesced(void)
{
	return emmc_idle;
}

bool usb_device_gadget_ums_is_active(void)
{
	return usb_ums_active;
}

bool usb_device_dma_is_quiesced(void)
{
	return usb_idle;
}

static void reset_state(void)
{
	ram_active = true;
	sd_idle = false;
	emmc_idle = false;
	usb_ums_active = false;
	usb_idle = true;
	ram_end_result = 0;
	sd_end_result = 0;
	emmc_end_result = 0;
	ram_end_calls = 0;
	sd_end_calls = 0;
	emmc_end_calls = 0;
	ram_stays_active = false;
	sd_stays_active = false;
	emmc_stays_active = false;
	usb_reactivates_after_emmc = false;
}

static void expect_result(
	enum skr_r228_profile13_platform_quiesce_result expected,
	unsigned ram_calls, unsigned sd_calls, unsigned emmc_calls)
{
	assert(skr_r228_profile13_platform_quiesce() == expected);
	assert(ram_end_calls == ram_calls);
	assert(sd_end_calls == sd_calls);
	assert(emmc_end_calls == emmc_calls);
}

static void check_quiesce_sequence(void)
{
	struct skr_r228_profile13_platform_ownership_ops incomplete = { 0 };

	assert(skr_r228_profile13_platform_quiesce_with_ops(NULL) ==
		SKR_R228_PROFILE13_PLATFORM_INVALID_ARGUMENT);
	assert(skr_r228_profile13_platform_quiesce_with_ops(&incomplete) ==
		SKR_R228_PROFILE13_PLATFORM_INVALID_ARGUMENT);

	reset_state();
	usb_ums_active = true;
	expect_result(SKR_R228_PROFILE13_PLATFORM_USB_BUSY, 0, 0, 0);

	reset_state();
	usb_idle = false;
	expect_result(SKR_R228_PROFILE13_PLATFORM_USB_BUSY, 0, 0, 0);

	reset_state();
	ram_end_result = 1;
	expect_result(SKR_R228_PROFILE13_PLATFORM_RAM_DISK_BUSY, 1, 0, 0);

	reset_state();
	ram_stays_active = true;
	expect_result(SKR_R228_PROFILE13_PLATFORM_RAM_DISK_BUSY, 1, 0, 0);

	reset_state();
	sd_end_result = 1;
	expect_result(SKR_R228_PROFILE13_PLATFORM_SD_BUSY, 1, 1, 0);

	reset_state();
	sd_stays_active = true;
	expect_result(SKR_R228_PROFILE13_PLATFORM_SD_BUSY, 1, 1, 0);

	reset_state();
	emmc_end_result = 1;
	expect_result(SKR_R228_PROFILE13_PLATFORM_EMMC_BUSY, 1, 1, 1);

	reset_state();
	emmc_stays_active = true;
	expect_result(SKR_R228_PROFILE13_PLATFORM_EMMC_BUSY, 1, 1, 1);

	reset_state();
	usb_reactivates_after_emmc = true;
	expect_result(SKR_R228_PROFILE13_PLATFORM_USB_BUSY, 1, 1, 1);

	reset_state();
	expect_result(SKR_R228_PROFILE13_PLATFORM_QUIESCED, 1, 1, 1);
	assert(skr_r228_profile13_platform_storage_is_quiesced());
}

static struct skr_r228_profile13_live_layout_inputs live_inputs(void)
{
	const struct skr_r228_profile13_live_layout_inputs inputs = {
		.runtime_address = UINT64_C(0x10000000),
		.runtime_size = SKR_R228_PROFILE13_RUNTIME_SIZE,
		.bundle_address = UINT64_C(0x20000000),
		.bundle_size = SKR_R228_PROFILE13_LIVE_BUNDLE_SIZE,
		.bundle_sha256 = skr_r228_profile13_live_bundle_sha256,
		.external_aperture_address = UINT64_C(0x40000000),
		.external_aperture_size = SKR_R228_PROFILE13_LIVE_APERTURE_SIZE,
		.iso_address = UINT64_C(0x80000000),
		.iso_size = SKR_R228_PROFILE13_LIVE_ISO_SIZE,
		.iso_sha256 = skr_r228_profile13_live_iso_sha256,
		.physical_spans_exclusive = 1,
		.storage_dma_quiesced = 1,
		.payload_chainloader_inactive = 1,
		.iso_media_immutable = 1,
	};

	return inputs;
}

static void check_observed_prepare(void)
{
	struct skr_r228_profile13_live_layout_inputs inputs = live_inputs();
	uint32_t mailbox[SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS];
	uint32_t before[SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS];

	memset(mailbox, 0xa5, sizeof mailbox);
	memcpy(before, mailbox, sizeof mailbox);
	reset_state();
	assert(skr_r228_profile13_live_prepare_observed(
		&inputs, mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS) ==
		SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
	assert(memcmp(mailbox, before, sizeof mailbox) == 0);
	assert(inputs.storage_dma_quiesced == 1);

	/* The observed adapter ignores a caller-supplied false/true storage bit. */
	ram_active = false;
	sd_idle = true;
	emmc_idle = true;
	inputs.storage_dma_quiesced = 0;
	assert(skr_r228_profile13_live_prepare_observed(
		&inputs, mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS) ==
		SKR_R228_PROFILE13_LAYOUT_VALID);
	assert(inputs.storage_dma_quiesced == 0);
	assert(mailbox[16] == SKR_R228_PROFILE13_LOADER_SIZE);
	assert(mailbox[33] == SKR_R228_PROFILE13_NUMBER);
	assert(mailbox[SKR_R228_PROFILE13_LIVE_ISO_POINTER_WORD] ==
		(uint32_t)inputs.iso_address);

	/* Other lease facts remain independent caller responsibilities. */
	inputs.physical_spans_exclusive = 0;
	memset(mailbox, 0x5a, sizeof mailbox);
	memcpy(before, mailbox, sizeof mailbox);
	assert(skr_r228_profile13_live_prepare_observed(
		&inputs, mailbox, SKR_R228_PROFILE13_LIVE_MAILBOX_WORDS) ==
		SKR_R228_PROFILE13_LAYOUT_EXCLUSIVE_LEASE_REQUIRED);
	assert(memcmp(mailbox, before, sizeof mailbox) == 0);
}

int main(void)
{
	check_quiesce_sequence();
	check_observed_prepare();
	puts("R228 profile13 platform ownership adapter: PASS; "
		"policy/readback only, no physical lease or hardware claim");
	return 0;
}
