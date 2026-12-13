/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WDT4_TMR9_CHECKED_H
#define EXO_WDT4_TMR9_CHECKED_H

#include <stdint.h>

/*
 * Pure transaction policy for Tegra WDT4 sourced by TMR9.  This proves only
 * the exact programmed PTV/CONFIG identity before and after a fixed, bounded
 * sequence.  WDT4 COMMAND is write-only on the adapter used here, so even a
 * successful stop receipt is not proof that the counter stopped or that a
 * future PMC reset reaches a recoverable image.
 */
#define EXO_WDT4_TMR9_PTV_ENABLE       UINT32_C(0x80000000)
#define EXO_WDT4_TMR9_PTV_PERIODIC     UINT32_C(0x40000000)
#define EXO_WDT4_TMR9_TICKS_MAX        UINT32_C(0x1fffffff)
#define EXO_WDT4_TMR9_CONFIG_PMCRESET  UINT32_C(0x00008019)
#define EXO_WDT4_TMR9_CONFIG_FIQ        UINT32_C(0x00002019)
#define EXO_WDT4_TMR9_UNLOCK_MAGIC     UINT32_C(0x0000c45a)
#define EXO_WDT4_TMR9_COMMAND_START    UINT32_C(0x00000001)
#define EXO_WDT4_TMR9_COMMAND_DISABLE  UINT32_C(0x00000002)
#define EXO_WDT4_TMR9_INTERRUPT_CLEAR  UINT32_C(0x40000000)
#define EXO_WDT4_TMR9_OBSERVE_READS    UINT32_C(4)

enum exo_wdt4_tmr9_register {
    EXO_WDT4_TMR9_REG_PTV = 0,
    EXO_WDT4_TMR9_REG_CONFIG,
    EXO_WDT4_TMR9_REG_COMMAND,
    EXO_WDT4_TMR9_REG_UNLOCK,
    EXO_WDT4_TMR9_REG_PCR
};

enum exo_wdt4_tmr9_result {
    EXO_WDT4_TMR9_INVALID = 0,
    EXO_WDT4_TMR9_REFUSED,
    EXO_WDT4_TMR9_OK,
    EXO_WDT4_TMR9_UNCERTAIN
};

enum exo_wdt4_tmr9_failure {
    EXO_WDT4_TMR9_FAILURE_NONE = 0,
    EXO_WDT4_TMR9_FAILURE_ARGUMENT,
    EXO_WDT4_TMR9_FAILURE_INITIAL_READ,
    EXO_WDT4_TMR9_FAILURE_INITIAL_STATE,
    EXO_WDT4_TMR9_FAILURE_UNLOCK_WRITE,
    EXO_WDT4_TMR9_FAILURE_PTV_WRITE,
    EXO_WDT4_TMR9_FAILURE_CONFIG_WRITE,
    EXO_WDT4_TMR9_FAILURE_START_WRITE,
    EXO_WDT4_TMR9_FAILURE_DISABLE_WRITE,
    EXO_WDT4_TMR9_FAILURE_CLEAR_WRITE,
    EXO_WDT4_TMR9_FAILURE_FINAL_READ,
    EXO_WDT4_TMR9_FAILURE_FINAL_STATE
};

enum exo_wdt4_tmr9_flag {
    EXO_WDT4_TMR9_INITIAL_OBSERVED = UINT32_C(1) << 0,
    EXO_WDT4_TMR9_UNLOCK_ATTEMPTED = UINT32_C(1) << 1,
    EXO_WDT4_TMR9_PTV_ATTEMPTED = UINT32_C(1) << 2,
    EXO_WDT4_TMR9_CONFIG_ATTEMPTED = UINT32_C(1) << 3,
    EXO_WDT4_TMR9_START_ATTEMPTED = UINT32_C(1) << 4,
    EXO_WDT4_TMR9_DISABLE_ATTEMPTED = UINT32_C(1) << 5,
    EXO_WDT4_TMR9_CLEAR_ATTEMPTED = UINT32_C(1) << 6,
    EXO_WDT4_TMR9_FINAL_OBSERVED = UINT32_C(1) << 7,
    EXO_WDT4_TMR9_PROGRAMMING_MATCHED = UINT32_C(1) << 8
};

struct exo_wdt4_tmr9_ops {
    int (*read)(void *context, enum exo_wdt4_tmr9_register reg,
        uint32_t *value);
    int (*write)(void *context, enum exo_wdt4_tmr9_register reg,
        uint32_t value);
};

/* Diagnostic data, not a serialized ABI.  write_count counts attempted MMIO
 * writes, including an operation whose adapter acknowledgement failed. */
struct exo_wdt4_tmr9_receipt {
    uint32_t expected_ptv;
    uint32_t expected_config;
    uint32_t initial_ptv;
    uint32_t initial_config;
    uint32_t final_ptv;
    uint32_t final_config;
    uint32_t flags;
    uint32_t read_count;
    uint32_t write_count;
    uint32_t result;
    uint32_t failure;
};

struct exo_wdt4_tmr9_observation {
    uint32_t ptv;
    uint32_t config;
};

static inline enum exo_wdt4_tmr9_result exo_wdt4_tmr9_finish(
    struct exo_wdt4_tmr9_receipt *receipt,
    enum exo_wdt4_tmr9_result result,
    enum exo_wdt4_tmr9_failure failure)
{
    if (receipt) {
        receipt->result = (uint32_t)result;
        receipt->failure = (uint32_t)failure;
    }
    return result;
}

/* Exactly four reads; no retry loop and no clock dependency. */
static inline int exo_wdt4_tmr9_observe_stable(
    const struct exo_wdt4_tmr9_ops *ops, void *context,
    struct exo_wdt4_tmr9_observation *out,
    struct exo_wdt4_tmr9_receipt *receipt)
{
    struct exo_wdt4_tmr9_observation first, second;

    if (!ops || !ops->read || !out || !receipt)
        return 0;
    if (!ops->read(context, EXO_WDT4_TMR9_REG_PTV, &first.ptv)) {
        ++receipt->read_count;
        return 0;
    }
    ++receipt->read_count;
    if (!ops->read(context, EXO_WDT4_TMR9_REG_CONFIG, &first.config)) {
        ++receipt->read_count;
        return 0;
    }
    ++receipt->read_count;
    if (!ops->read(context, EXO_WDT4_TMR9_REG_PTV, &second.ptv)) {
        ++receipt->read_count;
        return 0;
    }
    ++receipt->read_count;
    if (!ops->read(context, EXO_WDT4_TMR9_REG_CONFIG, &second.config)) {
        ++receipt->read_count;
        return 0;
    }
    ++receipt->read_count;
    if (first.ptv == UINT32_MAX || first.config == UINT32_MAX ||
        first.ptv != second.ptv || first.config != second.config)
        return 0;
    *out = first;
    return 1;
}

static inline int exo_wdt4_tmr9_write(
    const struct exo_wdt4_tmr9_ops *ops, void *context,
    enum exo_wdt4_tmr9_register reg, uint32_t value,
    uint32_t flag, struct exo_wdt4_tmr9_receipt *receipt)
{
    receipt->flags |= flag;
    ++receipt->write_count;
    return ops->write(context, reg, value);
}

static inline int exo_wdt4_tmr9_arguments_valid(
    const struct exo_wdt4_tmr9_ops *ops, uint32_t ticks,
    const struct exo_wdt4_tmr9_receipt *receipt)
{
    return ops && ops->read && ops->write && receipt && ticks &&
        ticks <= EXO_WDT4_TMR9_TICKS_MAX;
}

/* PTV==0 is the only observed idle predicate.  CONFIG is not cleared by the
 * legacy stop path, so accept only the three exact dormant identities seen at
 * cold initialization or left by the two existing WDT4 users. */
static inline int exo_wdt4_tmr9_dormant_identity(uint32_t ptv,
    uint32_t config)
{
    return ptv == 0 && (config == 0 ||
        config == EXO_WDT4_TMR9_CONFIG_FIQ ||
        config == EXO_WDT4_TMR9_CONFIG_PMCRESET);
}

static inline enum exo_wdt4_tmr9_result exo_wdt4_tmr9_arm_checked(
    const struct exo_wdt4_tmr9_ops *ops, void *context, uint32_t ticks,
    struct exo_wdt4_tmr9_receipt *receipt)
{
    if (receipt) {
        *receipt = (struct exo_wdt4_tmr9_receipt) {
            .expected_ptv = EXO_WDT4_TMR9_PTV_ENABLE |
                EXO_WDT4_TMR9_PTV_PERIODIC | ticks,
            .expected_config = EXO_WDT4_TMR9_CONFIG_PMCRESET,
            .initial_ptv = UINT32_MAX,
            .initial_config = UINT32_MAX,
            .final_ptv = UINT32_MAX,
            .final_config = UINT32_MAX,
            .result = EXO_WDT4_TMR9_INVALID,
            .failure = EXO_WDT4_TMR9_FAILURE_ARGUMENT
        };
    }
    if (!exo_wdt4_tmr9_arguments_valid(ops, ticks, receipt))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_INVALID,
            EXO_WDT4_TMR9_FAILURE_ARGUMENT);

    struct exo_wdt4_tmr9_observation observed;
    if (!exo_wdt4_tmr9_observe_stable(ops, context, &observed, receipt))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_REFUSED,
            EXO_WDT4_TMR9_FAILURE_INITIAL_READ);
    receipt->flags |= EXO_WDT4_TMR9_INITIAL_OBSERVED;
    receipt->initial_ptv = observed.ptv;
    receipt->initial_config = observed.config;
    if (!exo_wdt4_tmr9_dormant_identity(observed.ptv, observed.config))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_REFUSED,
            EXO_WDT4_TMR9_FAILURE_INITIAL_STATE);

    if (!exo_wdt4_tmr9_write(ops, context, EXO_WDT4_TMR9_REG_UNLOCK,
            EXO_WDT4_TMR9_UNLOCK_MAGIC, EXO_WDT4_TMR9_UNLOCK_ATTEMPTED,
            receipt))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_UNCERTAIN,
            EXO_WDT4_TMR9_FAILURE_UNLOCK_WRITE);
    if (!exo_wdt4_tmr9_write(ops, context, EXO_WDT4_TMR9_REG_PTV,
            receipt->expected_ptv, EXO_WDT4_TMR9_PTV_ATTEMPTED, receipt))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_UNCERTAIN,
            EXO_WDT4_TMR9_FAILURE_PTV_WRITE);
    if (!exo_wdt4_tmr9_write(ops, context, EXO_WDT4_TMR9_REG_CONFIG,
            receipt->expected_config, EXO_WDT4_TMR9_CONFIG_ATTEMPTED,
            receipt))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_UNCERTAIN,
            EXO_WDT4_TMR9_FAILURE_CONFIG_WRITE);
    if (!exo_wdt4_tmr9_write(ops, context, EXO_WDT4_TMR9_REG_COMMAND,
            EXO_WDT4_TMR9_COMMAND_START, EXO_WDT4_TMR9_START_ATTEMPTED,
            receipt))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_UNCERTAIN,
            EXO_WDT4_TMR9_FAILURE_START_WRITE);

    if (!exo_wdt4_tmr9_observe_stable(ops, context, &observed, receipt))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_UNCERTAIN,
            EXO_WDT4_TMR9_FAILURE_FINAL_READ);
    receipt->flags |= EXO_WDT4_TMR9_FINAL_OBSERVED;
    receipt->final_ptv = observed.ptv;
    receipt->final_config = observed.config;
    if (observed.ptv != receipt->expected_ptv ||
        observed.config != receipt->expected_config)
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_UNCERTAIN,
            EXO_WDT4_TMR9_FAILURE_FINAL_STATE);
    receipt->flags |= EXO_WDT4_TMR9_PROGRAMMING_MATCHED;
    return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_OK,
        EXO_WDT4_TMR9_FAILURE_NONE);
}

static inline enum exo_wdt4_tmr9_result exo_wdt4_tmr9_stop_checked(
    const struct exo_wdt4_tmr9_ops *ops, void *context, uint32_t ticks,
    struct exo_wdt4_tmr9_receipt *receipt)
{
    if (receipt) {
        *receipt = (struct exo_wdt4_tmr9_receipt) {
            .expected_ptv = EXO_WDT4_TMR9_PTV_ENABLE |
                EXO_WDT4_TMR9_PTV_PERIODIC | ticks,
            .expected_config = EXO_WDT4_TMR9_CONFIG_PMCRESET,
            .initial_ptv = UINT32_MAX,
            .initial_config = UINT32_MAX,
            .final_ptv = UINT32_MAX,
            .final_config = UINT32_MAX,
            .result = EXO_WDT4_TMR9_INVALID,
            .failure = EXO_WDT4_TMR9_FAILURE_ARGUMENT
        };
    }
    if (!exo_wdt4_tmr9_arguments_valid(ops, ticks, receipt))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_INVALID,
            EXO_WDT4_TMR9_FAILURE_ARGUMENT);

    struct exo_wdt4_tmr9_observation observed;
    if (!exo_wdt4_tmr9_observe_stable(ops, context, &observed, receipt))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_UNCERTAIN,
            EXO_WDT4_TMR9_FAILURE_INITIAL_READ);
    receipt->flags |= EXO_WDT4_TMR9_INITIAL_OBSERVED;
    receipt->initial_ptv = observed.ptv;
    receipt->initial_config = observed.config;
    if (observed.ptv != receipt->expected_ptv ||
        observed.config != receipt->expected_config)
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_UNCERTAIN,
            EXO_WDT4_TMR9_FAILURE_INITIAL_STATE);

    if (!exo_wdt4_tmr9_write(ops, context, EXO_WDT4_TMR9_REG_PTV, 0,
            EXO_WDT4_TMR9_PTV_ATTEMPTED, receipt))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_UNCERTAIN,
            EXO_WDT4_TMR9_FAILURE_PTV_WRITE);
    if (!exo_wdt4_tmr9_write(ops, context, EXO_WDT4_TMR9_REG_UNLOCK,
            EXO_WDT4_TMR9_UNLOCK_MAGIC, EXO_WDT4_TMR9_UNLOCK_ATTEMPTED,
            receipt))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_UNCERTAIN,
            EXO_WDT4_TMR9_FAILURE_UNLOCK_WRITE);
    if (!exo_wdt4_tmr9_write(ops, context, EXO_WDT4_TMR9_REG_COMMAND,
            EXO_WDT4_TMR9_COMMAND_START, EXO_WDT4_TMR9_START_ATTEMPTED,
            receipt))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_UNCERTAIN,
            EXO_WDT4_TMR9_FAILURE_START_WRITE);
    if (!exo_wdt4_tmr9_write(ops, context, EXO_WDT4_TMR9_REG_COMMAND,
            EXO_WDT4_TMR9_COMMAND_DISABLE,
            EXO_WDT4_TMR9_DISABLE_ATTEMPTED, receipt))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_UNCERTAIN,
            EXO_WDT4_TMR9_FAILURE_DISABLE_WRITE);
    if (!exo_wdt4_tmr9_write(ops, context, EXO_WDT4_TMR9_REG_PCR,
            EXO_WDT4_TMR9_INTERRUPT_CLEAR,
            EXO_WDT4_TMR9_CLEAR_ATTEMPTED, receipt))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_UNCERTAIN,
            EXO_WDT4_TMR9_FAILURE_CLEAR_WRITE);
    if (!exo_wdt4_tmr9_observe_stable(ops, context, &observed, receipt))
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_UNCERTAIN,
            EXO_WDT4_TMR9_FAILURE_FINAL_READ);
    receipt->flags |= EXO_WDT4_TMR9_FINAL_OBSERVED;
    receipt->final_ptv = observed.ptv;
    receipt->final_config = observed.config;
    if (observed.ptv || observed.config != receipt->expected_config)
        return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_UNCERTAIN,
            EXO_WDT4_TMR9_FAILURE_FINAL_STATE);
    receipt->flags |= EXO_WDT4_TMR9_PROGRAMMING_MATCHED;
    return exo_wdt4_tmr9_finish(receipt, EXO_WDT4_TMR9_OK,
        EXO_WDT4_TMR9_FAILURE_NONE);
}

#endif
