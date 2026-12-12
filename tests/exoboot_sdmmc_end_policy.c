/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include <storage/sdmmc_end_policy.h>

struct end_probe
{
	bool initialized;
	bool car_active;
	int quiesced_override;
	int management_allowed;
	int go_idle_result;
	bool end_clears_car;
	char trace[16];
	unsigned trace_len;
};

static void trace(struct end_probe *probe, char event)
{
	assert(probe->trace_len + 1 < sizeof(probe->trace));
	probe->trace[probe->trace_len++] = event;
	probe->trace[probe->trace_len] = '\0';
}

static int quiesced(void *context)
{
	struct end_probe *probe = context;

	trace(probe, 'Q');
	if (probe->quiesced_override >= 0)
		return probe->quiesced_override;
	return !probe->initialized && !probe->car_active;
}

static int management_allowed(void *context)
{
	struct end_probe *probe = context;

	trace(probe, 'M');
	return probe->management_allowed;
}

static int go_idle(void *context)
{
	struct end_probe *probe = context;

	trace(probe, 'G');
	return probe->go_idle_result;
}

static void controller_end(void *context)
{
	struct end_probe *probe = context;

	trace(probe, 'E');
	if (probe->end_clears_car)
		probe->car_active = false;
}

static void retire_software_state(void *context)
{
	struct end_probe *probe = context;

	trace(probe, 'R');
	probe->initialized = false;
}

static const struct sdmmc_end_ops end_ops = {
	.quiesced = quiesced,
	.management_allowed = management_allowed,
	.go_idle = go_idle,
	.controller_end = controller_end,
	.retire_software_state = retire_software_state,
};

static struct end_probe active_probe(void)
{
	const struct end_probe probe = {
		.initialized = true,
		.car_active = true,
		.quiesced_override = -1,
		.management_allowed = 1,
		.end_clears_car = true,
	};

	return probe;
}

static void check_idempotent_quiesced(void)
{
	struct end_probe probe = active_probe();

	probe.initialized = false;
	probe.car_active = false;
	assert(sdmmc_end_policy(&end_ops, &probe) == 0);
	assert(strcmp(probe.trace, "Q") == 0);
}

static void check_management_denial(void)
{
	struct end_probe probe = active_probe();

	probe.management_allowed = 0;
	assert(sdmmc_end_policy(&end_ops, &probe) != 0);
	assert(strcmp(probe.trace, "QM") == 0);
	assert(probe.initialized && probe.car_active);

	probe = active_probe();
	probe.management_allowed = 2;
	assert(sdmmc_end_policy(&end_ops, &probe) != 0);
	assert(strcmp(probe.trace, "QM") == 0);
}

static void check_go_idle_failure(void)
{
	struct end_probe probe = active_probe();

	probe.go_idle_result = 1;
	assert(sdmmc_end_policy(&end_ops, &probe) != 0);
	assert(strcmp(probe.trace, "QMG") == 0);
	assert(probe.initialized && probe.car_active);
}

static void check_final_car_readback(void)
{
	struct end_probe probe = active_probe();

	probe.end_clears_car = false;
	assert(sdmmc_end_policy(&end_ops, &probe) != 0);
	assert(strcmp(probe.trace, "QMGERQ") == 0);
	assert(!probe.initialized && probe.car_active);

	probe = active_probe();
	assert(sdmmc_end_policy(&end_ops, &probe) == 0);
	assert(strcmp(probe.trace, "QMGERQ") == 0);
	assert(!probe.initialized && !probe.car_active);
}

static void check_uncertain_predicates(void)
{
	struct end_probe probe = active_probe();

	probe.quiesced_override = 2;
	assert(sdmmc_end_policy(&end_ops, &probe) != 0);
	assert(strcmp(probe.trace, "QMGERQ") == 0);

	assert(sdmmc_end_policy(NULL, &probe) != 0);
	assert(sdmmc_end_policy(&(const struct sdmmc_end_ops) { 0 },
		&probe) != 0);
}

int main(void)
{
	check_idempotent_quiesced();
	check_management_denial();
	check_go_idle_failure();
	check_final_car_readback();
	check_uncertain_predicates();

	puts("SDMMC end policy: PASS; admission, GO_IDLE and CAR readback ordered");
	return 0;
}
