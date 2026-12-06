/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_EDCI_TRANSFER_H
#define EXOBOOT_EDCI_TRANSFER_H
#include <usb/usbd.h>
#include <usb/usb_transfer.h>

/* Experimental T210-only adapter. No production callers.
 * Caller owns an initialized, configured EDCI controller under the
 * EXO_USB_EDCI_EXPERIMENT lease (RUNNING). One transfer at a time.
 * Do not reset, reconfigure or hand off the controller, invoke another
 * EP1 operation, or release the lease until finish succeeds.
 * OUT data is valid only after COMPLETE; CANCELLED discards the data.
 * Clock is get_tmr_ms(); deadline does not prove DMA quiescence. */
int exo_edci_start(usb_dir_t direction, void *buffer, uint32_t length, uint32_t budget_ms);
enum exo_xfer_state exo_edci_poll(void);
int exo_edci_cancel(void);
int exo_edci_finish(uint32_t *actual);

#endif
