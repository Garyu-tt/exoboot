/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#include <usb/usbd.h>
#pragma GCC diagnostic pop

struct teardown_probe
{
	struct exo_usb_session *session;
	enum exo_usb_owner owner;
	bool quiesced;
	bool expected_reset_ep;
	unsigned end_calls;
	unsigned readback_calls;
	unsigned sequence;
};

static struct teardown_probe probe;

static void controller_end(bool reset_ep, bool only_controller)
{
	assert(probe.session);
	assert(probe.session->owner == probe.owner);
	assert(probe.session->phase == EXO_USB_STOPPING);
	assert(reset_ep == probe.expected_reset_ep);
	assert(!only_controller);
	assert(probe.sequence == 0);
	probe.sequence = 1;
	probe.end_calls++;
}

static bool hardware_is_quiesced(void)
{
	assert(probe.session);
	assert(probe.session->owner == probe.owner);
	assert(probe.session->phase == EXO_USB_STOPPING);
	assert(probe.sequence == 1);
	probe.sequence = 2;
	probe.readback_calls++;
	return probe.quiesced;
}

static usb_ops_t teardown_ops(void)
{
	const usb_ops_t ops = {
		.usbd_end = controller_end,
		.usbd_is_quiesced = hardware_is_quiesced,
	};

	return ops;
}

static struct exo_usb_session owned_session(enum exo_usb_owner owner,
	enum exo_usb_phase phase)
{
	const struct exo_usb_session session = {
		.owner = owner,
		.phase = phase,
	};

	return session;
}

static enum exo_usb_owner other_owner(enum exo_usb_owner owner)
{
	return owner == EXO_USB_PASSIVE ? EXO_USB_UMS :
		(enum exo_usb_owner)(owner + 1);
}

static void check_success(enum exo_usb_owner owner,
	enum exo_usb_phase phase, bool reset_ep)
{
	struct exo_usb_session session = owned_session(owner, phase);
	usb_ops_t ops = teardown_ops();

	probe = (struct teardown_probe) {
		.session = &session,
		.owner = owner,
		.quiesced = true,
		.expected_reset_ep = reset_ep,
	};

	assert(usb_ops_stop_teardown_release(&ops, &session, owner, reset_ep));
	assert(probe.end_calls == 1);
	assert(probe.readback_calls == 1);
	assert(probe.sequence == 2);
	assert(session.owner == EXO_USB_NONE);
	assert(session.phase == EXO_USB_IDLE);
}

static void check_failed_readback(enum exo_usb_owner owner)
{
	struct exo_usb_session session = owned_session(owner, EXO_USB_RUNNING);
	usb_ops_t ops = teardown_ops();
	enum exo_usb_owner replacement = other_owner(owner);

	probe = (struct teardown_probe) {
		.session = &session,
		.owner = owner,
		.expected_reset_ep = true,
	};

	assert(!usb_ops_stop_teardown_release(&ops, &session, owner, true));
	assert(probe.end_calls == 1);
	assert(probe.readback_calls == 1);
	assert(probe.sequence == 2);
	assert(session.owner == owner);
	assert(session.phase == EXO_USB_STOPPING);
	assert(!exo_usb_acquire(&session, replacement));
	assert(!exo_usb_request(&session, replacement, NULL, NULL));

	/* STOPPING is a fail-closed one-way latch for this preboot session. */
	assert(!usb_ops_stop_teardown_release(&ops, &session, owner, true));
	assert(probe.end_calls == 1);
	assert(probe.readback_calls == 1);
}

static void check_missing_readback(void)
{
	struct exo_usb_session session = owned_session(EXO_USB_HID,
		EXO_USB_RUNNING);
	usb_ops_t ops = teardown_ops();

	ops.usbd_is_quiesced = NULL;
	assert(!usb_ops_stop_teardown_release(&ops, &session, EXO_USB_HID,
		true));
	assert(session.owner == EXO_USB_HID);
	assert(session.phase == EXO_USB_RUNNING);
}

int main(void)
{
	static const enum exo_usb_owner owners[] = {
		EXO_USB_UMS,
		EXO_USB_HID,
		EXO_USB_REMOTE,
		EXO_USB_PASSIVE,
	};

	for (unsigned i = 0; i < sizeof(owners) / sizeof(owners[0]); i++)
	{
		check_success(owners[i], EXO_USB_STARTING, false);
		check_success(owners[i], EXO_USB_RUNNING, true);
		check_failed_readback(owners[i]);
	}
	check_missing_readback();

	puts("USB production teardown adapter: PASS; all owners are hardware-gated");
	return 0;
}
