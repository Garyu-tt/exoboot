/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_XDCI_TRANSFER_H
#define EXOBOOT_XDCI_TRANSFER_H
#include <usb/usbd.h>
#include <usb/usb_transfer.h>

/* T210B01 only, caller owns configured controller under XDCI_EXPERIMENT.
 * No production callers. Never use legacy EP1 ops concurrently.
 * A cancellation request does NOT stop DMA. Until verified cancellation
 * is implemented, CANCEL_REQUIRED retains ownership and the buffer
 * unless polling confirms a matching natural completion without faults.
 * No teardown, reuse, reconfigure or OS handoff is allowed in that state. */
int exo_xdci_start(usb_dir_t direction, void *buffer, uint32_t length, uint32_t budget_ms);
enum exo_xfer_state exo_xdci_poll(void);
int exo_xdci_cancel(void);
int exo_xdci_finish(uint32_t *actual);
#endif
