/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef USB_OWNERSHIP_H
#define USB_OWNERSHIP_H

/*
 * Minimal fail-closed observation used by physical-memory lease paths.
 * Controller code supplies CAR clock/reset readback and software ownership.
 * Exact booleans are intentional: corrupt or partially initialized snapshots
 * never become idle attestations.
 */
typedef struct _usb_dma_quiesce_observation_t
{
	unsigned owner_active;
	unsigned clock_enabled;
	unsigned reset_asserted;
} usb_dma_quiesce_observation_t;

static inline int usb_dma_observation_is_quiesced(
	const usb_dma_quiesce_observation_t *observation)
{
	return observation && observation->owner_active == 0 &&
		observation->clock_enabled == 0 &&
		observation->reset_asserted == 1;
}

#endif
