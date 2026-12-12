/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>

#include <usb/usb_ownership.h>

static void check_observation_contract(void)
{
	usb_dma_quiesce_observation_t observation = {
		.owner_active = 0,
		.clock_enabled = 0,
		.reset_asserted = 1,
	};
	unsigned negative_cases = 0;

	assert(usb_dma_observation_is_quiesced(&observation));
	assert(!usb_dma_observation_is_quiesced(NULL));
	negative_cases++;

#define REJECT(member, value) do { \
	usb_dma_quiesce_observation_t bad = observation; \
	bad.member = (value); \
	assert(!usb_dma_observation_is_quiesced(&bad)); \
	negative_cases++; \
} while (0)

	REJECT(owner_active, 1);
	REJECT(owner_active, 2);
	REJECT(clock_enabled, 1);
	REJECT(clock_enabled, 2);
	REJECT(reset_asserted, 0);
	REJECT(reset_asserted, 2);
#undef REJECT

	printf("Exoboot USB DMA quiescence observation: PASS "
		"(%u negative cases); policy only, no hardware claim\n",
		negative_cases);
}

int main(void)
{
	check_observation_contract();
	return 0;
}
