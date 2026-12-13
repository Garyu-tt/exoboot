/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_CCPLEX_CHECKED_H
#define EXOBOOT_P0_CCPLEX_CHECKED_H
#include <stdint.h>
#include "p0_bounded_wait.h"

/* Pure control-flow contract for the lab-only CPU0 owner.  The callbacks
 * perform the platform accesses; this file deliberately contains no MMIO.
 * Once the first mutating callback is attempted, every failure is followed
 * by one complete stop attempt.  Stop never short-circuits after an error. */
enum exo_p0_ccplex_result {
    EXO_P0_CCPLEX_INVALID,
    EXO_P0_CCPLEX_REFUSED,
    EXO_P0_CCPLEX_OK,
    EXO_P0_CCPLEX_FAILED,
    EXO_P0_CCPLEX_UNCERTAIN
};

enum exo_p0_ccplex_phase {
    EXO_P0_CCPLEX_IDLE,
    EXO_P0_CCPLEX_POWERING,
    EXO_P0_CCPLEX_REPAIRING,
    EXO_P0_CCPLEX_VECTOR_READY,
    EXO_P0_CCPLEX_RUNNING,
    EXO_P0_CCPLEX_STOPPING,
    EXO_P0_CCPLEX_STOPPED,
    EXO_P0_CCPLEX_QUARANTINED
};

enum exo_p0_ccplex_rail {
    EXO_P0_CCPLEX_CRAIL,
    EXO_P0_CCPLEX_C0NC,
    EXO_P0_CCPLEX_CE0
};

enum exo_p0_ccplex_gpio5_expect {
    EXO_P0_CCPLEX_GPIO5_SAFE_DISABLED,
    EXO_P0_CCPLEX_GPIO5_OUTPUT_LOW,
    EXO_P0_CCPLEX_GPIO5_OUTPUT_HIGH
};

/* MAX77620 GPIO5 is the Erista MAX77621 enable pin.  Bit 2 is the live
 * digital input, including while configured as an output.  Normal hw_init
 * leaves a physically-low input/open-drain value (0x02), checked cleanup
 * requires output-low (0x00), and enabled means config 0x09 plus input-high
 * for a combined readback of 0x0d.  Alternate routing is never admissible. */
static inline int exo_p0_ccplex_gpio5_readback(uint8_t alternate,
    uint8_t config, enum exo_p0_ccplex_gpio5_expect expected)
{
    if (alternate & (UINT8_C(1) << 5))
        return 0;
    switch (expected) {
    case EXO_P0_CCPLEX_GPIO5_SAFE_DISABLED:
        return config == UINT8_C(0x02) || config == UINT8_C(0x00);
    case EXO_P0_CCPLEX_GPIO5_OUTPUT_LOW:
        return config == UINT8_C(0x00);
    case EXO_P0_CCPLEX_GPIO5_OUTPUT_HIGH:
        return config == UINT8_C(0x0d);
    default:
        return 0;
    }
}

/* RAM_REPAIR_STS is a level completion indication, not a fresh-event bit.
 * It can remain asserted across a later checked CPU0 start.  A readable
 * pre-existing DONE state must therefore still allow an idempotent request;
 * all-ones remains the explicit MMIO read-fault sentinel. */
static inline int exo_p0_ccplex_repair_observation_readable(uint32_t value)
{
    return value != UINT32_MAX;
}

typedef uint32_t (*exo_p0_ccplex_repair_read)(void *context);
typedef void (*exo_p0_ccplex_repair_write)(void *context, uint32_t value);

static inline int exo_p0_ccplex_issue_repair_request(
    exo_p0_ccplex_repair_read read, exo_p0_ccplex_repair_write write,
    void *context, uint32_t request)
{
    if (!read || !write || !context || !request)
        return 0;
    if (!exo_p0_ccplex_repair_observation_readable(read(context)))
        return 0;
    write(context, request);
    return exo_p0_ccplex_repair_observation_readable(read(context));
}

enum exo_p0_ccplex_failure {
    EXO_P0_CCPLEX_FAIL_PREFLIGHT       = UINT32_C(1) << 0,
    EXO_P0_CCPLEX_FAIL_PMIC_ON         = UINT32_C(1) << 1,
    EXO_P0_CCPLEX_FAIL_CLOCK_ON        = UINT32_C(1) << 2,
    EXO_P0_CCPLEX_FAIL_CRAIL_ON        = UINT32_C(1) << 3,
    EXO_P0_CCPLEX_FAIL_C0NC_ON         = UINT32_C(1) << 4,
    EXO_P0_CCPLEX_FAIL_CE0_ON          = UINT32_C(1) << 5,
    EXO_P0_CCPLEX_FAIL_POWER_ON        = UINT32_C(1) << 6,
    EXO_P0_CCPLEX_FAIL_REPAIR_REQUEST  = UINT32_C(1) << 7,
    EXO_P0_CCPLEX_FAIL_REPAIR_WAIT     = UINT32_C(1) << 8,
    EXO_P0_CCPLEX_FAIL_VECTOR_WRITE    = UINT32_C(1) << 9,
    EXO_P0_CCPLEX_FAIL_VECTOR_READBACK = UINT32_C(1) << 10,
    EXO_P0_CCPLEX_FAIL_RESET_RELEASE   = UINT32_C(1) << 11,
    EXO_P0_CCPLEX_FAIL_RUNNING         = UINT32_C(1) << 12,
    EXO_P0_CCPLEX_FAIL_RESET_HOLD      = UINT32_C(1) << 13,
    EXO_P0_CCPLEX_FAIL_CE0_OFF         = UINT32_C(1) << 14,
    EXO_P0_CCPLEX_FAIL_C0NC_OFF        = UINT32_C(1) << 15,
    EXO_P0_CCPLEX_FAIL_CRAIL_OFF       = UINT32_C(1) << 16,
    EXO_P0_CCPLEX_FAIL_POWER_OFF       = UINT32_C(1) << 17,
    EXO_P0_CCPLEX_FAIL_CLOCK_OFF       = UINT32_C(1) << 18,
    EXO_P0_CCPLEX_FAIL_PMIC_OFF        = UINT32_C(1) << 19,
    EXO_P0_CCPLEX_FAIL_STOPPED         = UINT32_C(1) << 20
};

struct exo_p0_ccplex_report {
    enum exo_p0_ccplex_phase phase;
    enum exo_p0_ccplex_result result;
    enum exo_p0_wait_result repair_wait;
    uint32_t failures;
    uint32_t mutations;
    uint8_t release_attempted;
    uint8_t stop_attempted;
};

struct exo_p0_ccplex_ops {
    int (*preflight)(void *context, uint32_t entry);
    int (*pmic)(void *context, int enable);
    int (*clocks)(void *context, int enable);
    int (*rail)(void *context, enum exo_p0_ccplex_rail rail, int enable);
    int (*power_readback)(void *context, int enabled);
    int (*repair_request)(void *context);
    enum exo_p0_wait_result (*repair_wait)(void *context);
    int (*vector_write)(void *context, uint32_t entry);
    int (*vector_readback)(void *context, uint32_t entry);
    int (*resets)(void *context, int release);
    int (*running_readback)(void *context, uint32_t entry);
    int (*stopped_readback)(void *context);
};

static inline int exo_p0_ccplex_ops_valid(const struct exo_p0_ccplex_ops *ops)
{
    return ops && ops->preflight && ops->pmic && ops->clocks && ops->rail &&
        ops->power_readback && ops->repair_request && ops->repair_wait &&
        ops->vector_write && ops->vector_readback && ops->resets &&
        ops->running_readback && ops->stopped_readback;
}

static inline void exo_p0_ccplex_fail(struct exo_p0_ccplex_report *report,
    enum exo_p0_ccplex_failure failure)
{
    report->failures |= (uint32_t)failure;
}

static inline enum exo_p0_ccplex_result exo_p0_ccplex_stop_inner(
    const struct exo_p0_ccplex_ops *ops, void *context,
    struct exo_p0_ccplex_report *report, int after_start_failure)
{
    const uint32_t launch_failures = report->failures;
    report->phase = EXO_P0_CCPLEX_STOPPING;
    report->stop_attempted = 1;

    ++report->mutations;
    if (ops->resets(context, 0) != 1)
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_RESET_HOLD);
    ++report->mutations;
    if (ops->rail(context, EXO_P0_CCPLEX_CE0, 0) != 1)
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_CE0_OFF);
    ++report->mutations;
    if (ops->rail(context, EXO_P0_CCPLEX_C0NC, 0) != 1)
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_C0NC_OFF);
    ++report->mutations;
    if (ops->rail(context, EXO_P0_CCPLEX_CRAIL, 0) != 1)
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_CRAIL_OFF);
    if (ops->power_readback(context, 0) != 1)
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_POWER_OFF);
    ++report->mutations;
    if (ops->clocks(context, 0) != 1)
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_CLOCK_OFF);
    ++report->mutations;
    if (ops->pmic(context, 0) != 1)
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_PMIC_OFF);
    if (ops->stopped_readback(context) != 1)
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_STOPPED);

    if (report->failures != launch_failures) {
        report->phase = EXO_P0_CCPLEX_QUARANTINED;
        return report->result = EXO_P0_CCPLEX_UNCERTAIN;
    }
    report->phase = EXO_P0_CCPLEX_STOPPED;
    return report->result = after_start_failure ?
        EXO_P0_CCPLEX_FAILED : EXO_P0_CCPLEX_OK;
}

static inline enum exo_p0_ccplex_result exo_p0_ccplex_stop(
    const struct exo_p0_ccplex_ops *ops, void *context,
    struct exo_p0_ccplex_report *report)
{
    if (!report)
        return EXO_P0_CCPLEX_INVALID;
    *report = (struct exo_p0_ccplex_report){
        .phase = EXO_P0_CCPLEX_IDLE,
        .result = EXO_P0_CCPLEX_INVALID,
        .repair_wait = EXO_P0_WAIT_INVALID
    };
    if (!context || !exo_p0_ccplex_ops_valid(ops))
        return report->result;
    return exo_p0_ccplex_stop_inner(ops, context, report, 0);
}

static inline enum exo_p0_ccplex_result exo_p0_ccplex_start(
    const struct exo_p0_ccplex_ops *ops, void *context, uint32_t entry,
    struct exo_p0_ccplex_report *report)
{
    if (!report)
        return EXO_P0_CCPLEX_INVALID;
    *report = (struct exo_p0_ccplex_report){
        .phase = EXO_P0_CCPLEX_IDLE,
        .result = EXO_P0_CCPLEX_INVALID,
        .repair_wait = EXO_P0_WAIT_INVALID
    };
    if (!context || !exo_p0_ccplex_ops_valid(ops) || !entry || (entry & 3))
        return report->result;
    if (ops->preflight(context, entry) != 1) {
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_PREFLIGHT);
        return report->result = EXO_P0_CCPLEX_REFUSED;
    }

    report->phase = EXO_P0_CCPLEX_POWERING;
    ++report->mutations;
    if (ops->pmic(context, 1) != 1) {
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_PMIC_ON);
        goto cleanup;
    }
    ++report->mutations;
    if (ops->clocks(context, 1) != 1) {
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_CLOCK_ON);
        goto cleanup;
    }
    ++report->mutations;
    if (ops->rail(context, EXO_P0_CCPLEX_CRAIL, 1) != 1) {
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_CRAIL_ON);
        goto cleanup;
    }
    ++report->mutations;
    if (ops->rail(context, EXO_P0_CCPLEX_C0NC, 1) != 1) {
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_C0NC_ON);
        goto cleanup;
    }
    ++report->mutations;
    if (ops->rail(context, EXO_P0_CCPLEX_CE0, 1) != 1) {
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_CE0_ON);
        goto cleanup;
    }
    if (ops->power_readback(context, 1) != 1) {
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_POWER_ON);
        goto cleanup;
    }

    report->phase = EXO_P0_CCPLEX_REPAIRING;
    ++report->mutations;
    if (ops->repair_request(context) != 1) {
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_REPAIR_REQUEST);
        goto cleanup;
    }
    report->repair_wait = ops->repair_wait(context);
    if (report->repair_wait != EXO_P0_WAIT_READY) {
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_REPAIR_WAIT);
        goto cleanup;
    }

    ++report->mutations;
    if (ops->vector_write(context, entry) != 1) {
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_VECTOR_WRITE);
        goto cleanup;
    }
    if (ops->vector_readback(context, entry) != 1) {
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_VECTOR_READBACK);
        goto cleanup;
    }
    report->phase = EXO_P0_CCPLEX_VECTOR_READY;

    ++report->mutations;
    report->release_attempted = 1;
    if (ops->resets(context, 1) != 1) {
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_RESET_RELEASE);
        goto cleanup;
    }
    if (ops->running_readback(context, entry) != 1) {
        exo_p0_ccplex_fail(report, EXO_P0_CCPLEX_FAIL_RUNNING);
        goto cleanup;
    }
    report->phase = EXO_P0_CCPLEX_RUNNING;
    return report->result = EXO_P0_CCPLEX_OK;

cleanup:
    return exo_p0_ccplex_stop_inner(ops, context, report, 1);
}
#endif
