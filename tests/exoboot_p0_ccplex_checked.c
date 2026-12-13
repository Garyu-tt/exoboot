/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include <string.h>
#include "../exoboot/core/p0_ccplex_checked.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d\n", __LINE__); return 1; } } while (0)
#define EVENT_BIT(x) (UINT64_C(1) << (x))

enum event {
    EV_PREFLIGHT = 1,
    EV_PMIC_ON,
    EV_CLOCK_ON,
    EV_CRAIL_ON,
    EV_C0NC_ON,
    EV_CE0_ON,
    EV_POWER_ON,
    EV_REPAIR_REQUEST,
    EV_REPAIR_WAIT,
    EV_VECTOR_WRITE,
    EV_VECTOR_READBACK,
    EV_RESET_RELEASE,
    EV_RUNNING,
    EV_RESET_HOLD,
    EV_CE0_OFF,
    EV_C0NC_OFF,
    EV_CRAIL_OFF,
    EV_POWER_OFF,
    EV_CLOCK_OFF,
    EV_PMIC_OFF,
    EV_STOPPED
};

struct mock {
    uint64_t fail;
    enum exo_p0_wait_result wait;
    unsigned log[64], count;
};

struct repair_mmio {
    uint32_t before, after, written;
    unsigned reads, writes;
};

static uint32_t repair_mmio_read(void *context)
{
    struct repair_mmio *mmio = context;
    return mmio->reads++ ? mmio->after : mmio->before;
}

static void repair_mmio_write(void *context, uint32_t value)
{
    struct repair_mmio *mmio = context;
    ++mmio->writes;
    mmio->written = value;
}

static int event(struct mock *mock, unsigned value)
{
    mock->log[mock->count++] = value;
    return !(mock->fail & EVENT_BIT(value));
}

static int preflight(void *context, uint32_t entry)
{
	if (entry != UINT32_C(0x81200000))
		return 0;
    return event(context, EV_PREFLIGHT);
}

static int pmic(void *context, int enable)
{
    return event(context, enable ? EV_PMIC_ON : EV_PMIC_OFF);
}

static int clocks(void *context, int enable)
{
    return event(context, enable ? EV_CLOCK_ON : EV_CLOCK_OFF);
}

static int rail(void *context, enum exo_p0_ccplex_rail selected, int enable)
{
    static const unsigned on[] = { EV_CRAIL_ON, EV_C0NC_ON, EV_CE0_ON };
    static const unsigned off[] = { EV_CRAIL_OFF, EV_C0NC_OFF, EV_CE0_OFF };
    if ((unsigned)selected >= sizeof on / sizeof on[0])
        return 0;
    return event(context, enable ? on[selected] : off[selected]);
}

static int power_readback(void *context, int enable)
{
    return event(context, enable ? EV_POWER_ON : EV_POWER_OFF);
}

static int repair_request(void *context)
{
    return event(context, EV_REPAIR_REQUEST);
}

static enum exo_p0_wait_result repair_wait(void *context)
{
    struct mock *mock = context;
    event(mock, EV_REPAIR_WAIT);
    return (mock->fail & EVENT_BIT(EV_REPAIR_WAIT)) ?
        EXO_P0_WAIT_READ_FAULT : mock->wait;
}

static int vector_write(void *context, uint32_t entry)
{
    (void)entry;
    return event(context, EV_VECTOR_WRITE);
}

static int vector_readback(void *context, uint32_t entry)
{
    (void)entry;
    return event(context, EV_VECTOR_READBACK);
}

static int resets(void *context, int release)
{
    return event(context, release ? EV_RESET_RELEASE : EV_RESET_HOLD);
}

static int running_readback(void *context, uint32_t entry)
{
    (void)entry;
    return event(context, EV_RUNNING);
}

static int stopped_readback(void *context)
{
    return event(context, EV_STOPPED);
}

static const struct exo_p0_ccplex_ops ops = {
    preflight, pmic, clocks, rail, power_readback, repair_request, repair_wait,
    vector_write, vector_readback, resets, running_readback, stopped_readback
};

static int saw(const struct mock *mock, unsigned wanted)
{
    for (unsigned i = 0; i < mock->count; ++i)
        if (mock->log[i] == wanted)
            return 1;
    return 0;
}

static int full_stop_tail(const struct mock *mock)
{
    static const unsigned expected[] = {
        EV_RESET_HOLD, EV_CE0_OFF, EV_C0NC_OFF, EV_CRAIL_OFF,
        EV_POWER_OFF, EV_CLOCK_OFF, EV_PMIC_OFF, EV_STOPPED
    };
    if (mock->count < sizeof expected / sizeof expected[0])
        return 0;
    const unsigned base = mock->count - (unsigned)(sizeof expected / sizeof expected[0]);
    return !memcmp(mock->log + base, expected, sizeof expected);
}

int main(void)
{
    const uint32_t entry = UINT32_C(0x81200000);
    struct exo_p0_ccplex_report report;
    unsigned cases = 0;

    CHECK(exo_p0_ccplex_gpio5_readback(0, 0x02,
        EXO_P0_CCPLEX_GPIO5_SAFE_DISABLED));
    CHECK(exo_p0_ccplex_gpio5_readback(0, 0x00,
        EXO_P0_CCPLEX_GPIO5_SAFE_DISABLED));
    CHECK(exo_p0_ccplex_gpio5_readback(0, 0x00,
        EXO_P0_CCPLEX_GPIO5_OUTPUT_LOW));
    CHECK(exo_p0_ccplex_gpio5_readback(0, 0x0d,
        EXO_P0_CCPLEX_GPIO5_OUTPUT_HIGH));
    CHECK(!exo_p0_ccplex_gpio5_readback(0, 0x02,
        EXO_P0_CCPLEX_GPIO5_OUTPUT_LOW));
    CHECK(!exo_p0_ccplex_gpio5_readback(0, 0x09,
        EXO_P0_CCPLEX_GPIO5_SAFE_DISABLED));
    CHECK(!exo_p0_ccplex_gpio5_readback(0, 0x08,
        EXO_P0_CCPLEX_GPIO5_OUTPUT_HIGH));
    CHECK(!exo_p0_ccplex_gpio5_readback(0, 0x09,
        EXO_P0_CCPLEX_GPIO5_OUTPUT_HIGH));
    CHECK(!exo_p0_ccplex_gpio5_readback(0, 0x04,
        EXO_P0_CCPLEX_GPIO5_OUTPUT_LOW));
    CHECK(!exo_p0_ccplex_gpio5_readback(0, 0x01,
        EXO_P0_CCPLEX_GPIO5_SAFE_DISABLED));
    CHECK(!exo_p0_ccplex_gpio5_readback(UINT8_C(1) << 5, 0x00,
        EXO_P0_CCPLEX_GPIO5_SAFE_DISABLED));
    CHECK(!exo_p0_ccplex_gpio5_readback(UINT8_C(1) << 5, 0x0d,
        EXO_P0_CCPLEX_GPIO5_OUTPUT_HIGH));
    CHECK(!exo_p0_ccplex_gpio5_readback(0, 0,
        (enum exo_p0_ccplex_gpio5_expect)99));

    CHECK(exo_p0_ccplex_repair_observation_readable(0));
    CHECK(exo_p0_ccplex_repair_observation_readable(UINT32_C(1)));
    CHECK(exo_p0_ccplex_repair_observation_readable(UINT32_C(2)));
    CHECK(exo_p0_ccplex_repair_observation_readable(UINT32_C(3)));
    CHECK(!exo_p0_ccplex_repair_observation_readable(UINT32_MAX));

    static const uint32_t accepted_before[] = {
        UINT32_C(0), UINT32_C(2), UINT32_C(3)
    };
    for (unsigned i = 0;
         i < sizeof accepted_before / sizeof accepted_before[0]; ++i) {
        struct repair_mmio mmio = {
            .before = accepted_before[i], .after = UINT32_C(2)
        };
        CHECK(exo_p0_ccplex_issue_repair_request(repair_mmio_read,
            repair_mmio_write, &mmio, UINT32_C(1)));
        CHECK(mmio.reads == 2 && mmio.writes == 1 &&
            mmio.written == UINT32_C(1));
    }
    struct repair_mmio repair_fault = {
        .before = UINT32_MAX, .after = UINT32_C(2)
    };
    CHECK(!exo_p0_ccplex_issue_repair_request(repair_mmio_read,
        repair_mmio_write, &repair_fault, UINT32_C(1)));
    CHECK(repair_fault.reads == 1 && repair_fault.writes == 0);
    repair_fault = (struct repair_mmio){
        .before = UINT32_C(0), .after = UINT32_MAX
    };
    CHECK(!exo_p0_ccplex_issue_repair_request(repair_mmio_read,
        repair_mmio_write, &repair_fault, UINT32_C(1)));
    CHECK(repair_fault.reads == 2 && repair_fault.writes == 1 &&
        repair_fault.written == UINT32_C(1));
    CHECK(!exo_p0_ccplex_issue_repair_request(NULL, repair_mmio_write,
        &repair_fault, UINT32_C(1)));
    CHECK(!exo_p0_ccplex_issue_repair_request(repair_mmio_read, NULL,
        &repair_fault, UINT32_C(1)));
    CHECK(!exo_p0_ccplex_issue_repair_request(repair_mmio_read,
        repair_mmio_write, NULL, UINT32_C(1)));
    CHECK(!exo_p0_ccplex_issue_repair_request(repair_mmio_read,
        repair_mmio_write, &repair_fault, 0));

    struct mock mock = { .wait = EXO_P0_WAIT_READY };
    CHECK(exo_p0_ccplex_start(&ops, &mock, entry, &report) == EXO_P0_CCPLEX_OK);
    CHECK(report.phase == EXO_P0_CCPLEX_RUNNING && report.failures == 0);
    CHECK(report.mutations == 8 && report.release_attempted && !report.stop_attempted);
    CHECK(mock.count == EV_RUNNING && mock.log[0] == EV_PREFLIGHT &&
        mock.log[EV_RUNNING - 1] == EV_RUNNING);

    mock = (struct mock){ .wait = EXO_P0_WAIT_READY };
    CHECK(exo_p0_ccplex_stop(&ops, &mock, &report) == EXO_P0_CCPLEX_OK);
    CHECK(report.phase == EXO_P0_CCPLEX_STOPPED && report.stop_attempted);
    CHECK(report.mutations == 6 && report.failures == 0 && full_stop_tail(&mock));

    mock = (struct mock){ .fail = EVENT_BIT(EV_PREFLIGHT), .wait = EXO_P0_WAIT_READY };
    CHECK(exo_p0_ccplex_start(&ops, &mock, entry, &report) == EXO_P0_CCPLEX_REFUSED);
    CHECK(report.failures == EXO_P0_CCPLEX_FAIL_PREFLIGHT && mock.count == 1);
    CHECK(!report.mutations && !report.stop_attempted && !report.release_attempted);

    static const uint32_t start_failure[] = {
        0,
        0,
        EXO_P0_CCPLEX_FAIL_PMIC_ON,
        EXO_P0_CCPLEX_FAIL_CLOCK_ON,
        EXO_P0_CCPLEX_FAIL_CRAIL_ON,
        EXO_P0_CCPLEX_FAIL_C0NC_ON,
        EXO_P0_CCPLEX_FAIL_CE0_ON,
        EXO_P0_CCPLEX_FAIL_POWER_ON,
        EXO_P0_CCPLEX_FAIL_REPAIR_REQUEST,
        EXO_P0_CCPLEX_FAIL_REPAIR_WAIT,
        EXO_P0_CCPLEX_FAIL_VECTOR_WRITE,
        EXO_P0_CCPLEX_FAIL_VECTOR_READBACK,
        EXO_P0_CCPLEX_FAIL_RESET_RELEASE,
        EXO_P0_CCPLEX_FAIL_RUNNING
    };
    for (unsigned failed = EV_PMIC_ON; failed <= EV_RUNNING; ++failed) {
        mock = (struct mock){ .fail = EVENT_BIT(failed), .wait = EXO_P0_WAIT_READY };
        CHECK(exo_p0_ccplex_start(&ops, &mock, entry, &report) == EXO_P0_CCPLEX_FAILED);
        CHECK(report.failures == start_failure[failed]);
        CHECK(report.stop_attempted && full_stop_tail(&mock));
        CHECK(report.release_attempted == (failed >= EV_RESET_RELEASE));
        CHECK(!saw(&mock, EV_RESET_RELEASE) || failed >= EV_RESET_RELEASE);
        ++cases;
    }

    static const uint32_t stop_failure[] = {
        [EV_RESET_HOLD] = EXO_P0_CCPLEX_FAIL_RESET_HOLD,
        [EV_CE0_OFF] = EXO_P0_CCPLEX_FAIL_CE0_OFF,
        [EV_C0NC_OFF] = EXO_P0_CCPLEX_FAIL_C0NC_OFF,
        [EV_CRAIL_OFF] = EXO_P0_CCPLEX_FAIL_CRAIL_OFF,
        [EV_POWER_OFF] = EXO_P0_CCPLEX_FAIL_POWER_OFF,
        [EV_CLOCK_OFF] = EXO_P0_CCPLEX_FAIL_CLOCK_OFF,
        [EV_PMIC_OFF] = EXO_P0_CCPLEX_FAIL_PMIC_OFF,
        [EV_STOPPED] = EXO_P0_CCPLEX_FAIL_STOPPED
    };
    for (unsigned failed = EV_RESET_HOLD; failed <= EV_STOPPED; ++failed) {
        mock = (struct mock){ .fail = EVENT_BIT(failed), .wait = EXO_P0_WAIT_READY };
        CHECK(exo_p0_ccplex_stop(&ops, &mock, &report) == EXO_P0_CCPLEX_UNCERTAIN);
        CHECK(report.failures == stop_failure[failed] && full_stop_tail(&mock));
        CHECK(report.phase == EXO_P0_CCPLEX_QUARANTINED && report.mutations == 6);
        ++cases;

        mock = (struct mock){
            .fail = EVENT_BIT(EV_PMIC_ON) | EVENT_BIT(failed),
            .wait = EXO_P0_WAIT_READY
        };
        CHECK(exo_p0_ccplex_start(&ops, &mock, entry, &report) == EXO_P0_CCPLEX_UNCERTAIN);
        CHECK((report.failures & EXO_P0_CCPLEX_FAIL_PMIC_ON) &&
            (report.failures & stop_failure[failed]));
        CHECK(full_stop_tail(&mock) && report.phase == EXO_P0_CCPLEX_QUARANTINED);
        ++cases;
    }

    const enum exo_p0_wait_result waits[] = {
        EXO_P0_WAIT_INVALID, EXO_P0_WAIT_DEADLINE, EXO_P0_WAIT_READ_FAULT,
        EXO_P0_WAIT_CLOCK_FAULT, EXO_P0_WAIT_POLL_LIMIT
    };
    for (unsigned i = 0; i < sizeof waits / sizeof waits[0]; ++i) {
        mock = (struct mock){ .wait = waits[i] };
        CHECK(exo_p0_ccplex_start(&ops, &mock, entry, &report) == EXO_P0_CCPLEX_FAILED);
        CHECK(report.repair_wait == waits[i] &&
            report.failures == EXO_P0_CCPLEX_FAIL_REPAIR_WAIT && full_stop_tail(&mock));
        ++cases;
    }

    mock = (struct mock){ .wait = EXO_P0_WAIT_READY };
    CHECK(exo_p0_ccplex_start(NULL, &mock, entry, &report) == EXO_P0_CCPLEX_INVALID);
    CHECK(exo_p0_ccplex_start(&ops, NULL, entry, &report) == EXO_P0_CCPLEX_INVALID);
    CHECK(exo_p0_ccplex_start(&ops, &mock, 0, &report) == EXO_P0_CCPLEX_INVALID);
    CHECK(exo_p0_ccplex_start(&ops, &mock, entry + 2, &report) == EXO_P0_CCPLEX_INVALID);
    CHECK(exo_p0_ccplex_start(&ops, &mock, entry, NULL) == EXO_P0_CCPLEX_INVALID);
    CHECK(exo_p0_ccplex_stop(NULL, &mock, &report) == EXO_P0_CCPLEX_INVALID);
    CHECK(exo_p0_ccplex_stop(&ops, NULL, &report) == EXO_P0_CCPLEX_INVALID);
    CHECK(exo_p0_ccplex_stop(&ops, &mock, NULL) == EXO_P0_CCPLEX_INVALID);
    CHECK(mock.count == 0);

    struct exo_p0_ccplex_ops missing = ops;
    missing.stopped_readback = NULL;
    CHECK(exo_p0_ccplex_start(&missing, &mock, entry, &report) == EXO_P0_CCPLEX_INVALID);
    CHECK(exo_p0_ccplex_stop(&missing, &mock, &report) == EXO_P0_CCPLEX_INVALID);
    CHECK(mock.count == 0);

    printf("P0 checked CCPLEX: GPIO5 states + %u injected start/stop/wait failures; full cleanup PASS\n",
        cases);
    return 0;
}
