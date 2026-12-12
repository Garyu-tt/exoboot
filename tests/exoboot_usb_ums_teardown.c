/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>

#include <usb/usb_session.h>

struct teardown_probe {
	struct exo_usb_session *session;
	int readback;
	unsigned teardown_calls;
	unsigned readback_calls;
	unsigned sequence;
};

static void controller_teardown(void *opaque)
{
	struct teardown_probe *probe = opaque;

	assert(probe);
	assert(probe->session);
	assert(probe->session->owner == EXO_USB_UMS);
	assert(probe->session->phase == EXO_USB_STOPPING);
	assert(probe->sequence == 0);
	probe->sequence = 1;
	probe->teardown_calls++;
}

static int hardware_is_quiesced(void *opaque)
{
	struct teardown_probe *probe = opaque;

	assert(probe);
	assert(probe->session);
	assert(probe->session->owner == EXO_USB_UMS);
	assert(probe->session->phase == EXO_USB_STOPPING);
	assert(probe->sequence == 1);
	probe->sequence = 2;
	probe->readback_calls++;
	return probe->readback;
}

static const struct exo_usb_teardown_ops teardown_ops = {
	.controller_teardown = controller_teardown,
	.hardware_is_quiesced = hardware_is_quiesced,
};

static struct exo_usb_session owned_session(enum exo_usb_phase phase)
{
	const struct exo_usb_session session = {
		.owner = EXO_USB_UMS,
		.phase = phase,
	};

	return session;
}

static void check_success(enum exo_usb_phase initial_phase)
{
	struct exo_usb_session session = owned_session(initial_phase);
	struct teardown_probe probe = {
		.session = &session,
		.readback = 1,
	};

	assert(exo_usb_stop_teardown_release(&session, EXO_USB_UMS,
		&teardown_ops, &probe));
	assert(probe.teardown_calls == 1);
	assert(probe.readback_calls == 1);
	assert(probe.sequence == 2);
	assert(session.owner == EXO_USB_NONE);
	assert(session.phase == EXO_USB_IDLE);
}

static void check_failed_readback(int readback)
{
	struct exo_usb_session session = owned_session(EXO_USB_RUNNING);
	struct teardown_probe probe = {
		.session = &session,
		.readback = readback,
	};

	assert(!exo_usb_stop_teardown_release(&session, EXO_USB_UMS,
		&teardown_ops, &probe));
	assert(probe.teardown_calls == 1);
	assert(probe.readback_calls == 1);
	assert(probe.sequence == 2);
	assert(session.owner == EXO_USB_UMS);
	assert(session.phase == EXO_USB_STOPPING);

	/* A failed readback is a one-way latch for this preboot session. */
	assert(!exo_usb_stop_teardown_release(&session, EXO_USB_UMS,
		&teardown_ops, &probe));
	assert(probe.teardown_calls == 1);
	assert(probe.readback_calls == 1);
}

static void check_invalid_entry(void)
{
	struct exo_usb_session session = owned_session(EXO_USB_RUNNING);
	struct teardown_probe probe = {
		.session = &session,
		.readback = 1,
	};
	const struct exo_usb_teardown_ops missing_readback = {
		.controller_teardown = controller_teardown,
	};

	assert(!exo_usb_stop_teardown_release(&session, EXO_USB_UMS,
		NULL, &probe));
	assert(!exo_usb_stop_teardown_release(&session, EXO_USB_UMS,
		&missing_readback, &probe));
	assert(session.owner == EXO_USB_UMS);
	assert(session.phase == EXO_USB_RUNNING);
	assert(!probe.teardown_calls && !probe.readback_calls);

	session.owner = EXO_USB_HID;
	assert(!exo_usb_stop_teardown_release(&session, EXO_USB_UMS,
		&teardown_ops, &probe));
	assert(session.owner == EXO_USB_HID);
	assert(session.phase == EXO_USB_RUNNING);
	assert(!probe.teardown_calls && !probe.readback_calls);
}

int main(void)
{
	check_success(EXO_USB_STARTING);
	check_success(EXO_USB_RUNNING);
	check_failed_readback(0);
	check_failed_readback(2);
	check_invalid_entry();

	puts("UMS teardown ownership seam: PASS; STOPPING/readback/release order enforced");
	return 0;
}
