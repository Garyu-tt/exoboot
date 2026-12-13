/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_BPMP_CACHE_LINE_CHECKED_H
#define EXOBOOT_P0_BPMP_CACHE_LINE_CHECKED_H
#include <stdint.h>
#include "p0_bounded_wait.h"
#include "p0_bpmp_cache_sample.h"

#define EXO_P0_BPMP_CACHE_LINE_BYTES UINT32_C(32)
#define EXO_P0_BPMP_CACHE_DRAM_START UINT32_C(0x80000000)
#define EXO_P0_BPMP_CACHE_INVALID_LINE_REQUEST UINT32_C(10)
#define EXO_P0_BPMP_CACHE_LINE_MAX_BUDGET_US UINT32_C(10000)

enum exo_p0_bpmp_cache_line_flag {
    EXO_P0_BPMP_LINE_INITIAL_READ = 1u << 0,
    EXO_P0_BPMP_LINE_INITIAL_CLEAR = 1u << 1,
    EXO_P0_BPMP_LINE_ARMED_READ = 1u << 2,
    EXO_P0_BPMP_LINE_ADDRESS_WRITTEN = 1u << 3,
    EXO_P0_BPMP_LINE_READBACK_SUPPORTED = 1u << 4,
    EXO_P0_BPMP_LINE_ADDRESS_MATCHED = 1u << 5,
    EXO_P0_BPMP_LINE_REQUEST_ISSUED = 1u << 6,
    EXO_P0_BPMP_LINE_FINAL_READ = 1u << 7,
    EXO_P0_BPMP_LINE_FINAL_ADDRESS_MATCHED = 1u << 8,
    EXO_P0_BPMP_LINE_FINAL_CLEAR_ATTEMPTED = 1u << 9,
    EXO_P0_BPMP_LINE_FINAL_CLEAR_VERIFIED = 1u << 10
};

enum exo_p0_bpmp_cache_line_failure {
    EXO_P0_BPMP_LINE_FAILURE_NONE,
    EXO_P0_BPMP_LINE_FAILURE_ARGUMENT,
    EXO_P0_BPMP_LINE_FAILURE_NON_DRAM,
    EXO_P0_BPMP_LINE_FAILURE_ALIGNMENT,
    EXO_P0_BPMP_LINE_FAILURE_INITIAL_READ,
    EXO_P0_BPMP_LINE_FAILURE_ARMED_READ,
    EXO_P0_BPMP_LINE_FAILURE_STALE_TERMINAL,
    EXO_P0_BPMP_LINE_FAILURE_ADDRESS_READ,
    EXO_P0_BPMP_LINE_FAILURE_ADDRESS_MISMATCH,
    EXO_P0_BPMP_LINE_FAILURE_FINAL_READ,
    EXO_P0_BPMP_LINE_FAILURE_FINAL_ADDRESS_READ,
    EXO_P0_BPMP_LINE_FAILURE_FINAL_ADDRESS_MISMATCH,
    EXO_P0_BPMP_LINE_FAILURE_TERMINAL_ERROR,
    EXO_P0_BPMP_LINE_FAILURE_DONE_MISSING,
    EXO_P0_BPMP_LINE_FAILURE_FINAL_CLEAR_READ,
    EXO_P0_BPMP_LINE_FAILURE_FINAL_CLEAR_STUCK,
    EXO_P0_BPMP_LINE_FAILURE_WAIT
};

struct exo_p0_bpmp_cache_line_ops {
    uint32_t (*clock)(void *context);
    uint32_t (*config)(void *context);
    uint32_t (*events)(void *context);
    uint32_t (*address)(void *context); /* Optional readback. */
    void (*clear)(void *context, uint32_t mask);
    void (*write_address)(void *context, uint32_t address);
    void (*request)(void *context, uint32_t value);
};

/* This is a diagnostic receipt, not a serialized ABI. UINT32_MAX denotes an
 * unavailable register observation. result is an exo_p0_wait_result and
 * failure is an exo_p0_bpmp_cache_line_failure. */
struct exo_p0_bpmp_cache_line_receipt {
    uint32_t requested_address;
    uint32_t initial_config;
    uint32_t initial_events;
    uint32_t armed_config;
    uint32_t armed_events;
    uint32_t observed_address;
    uint32_t final_config;
    uint32_t final_events;
    uint32_t final_address;
    uint32_t post_clear_events;
    uint32_t request;
    uint32_t flags;
    uint32_t clear_count;
    uint32_t result;
    uint32_t failure;
};

struct exo_p0_bpmp_cache_line_wait {
    const struct exo_p0_bpmp_cache_line_ops *ops;
    void *context;
    uint32_t enabled;
    uint32_t done;
    uint32_t error;
};

static inline uint32_t exo_p0_bpmp_cache_line_clock(void *opaque)
{
    struct exo_p0_bpmp_cache_line_wait *wait = opaque;
    return wait->ops->clock(wait->context);
}

static inline enum exo_p0_sample exo_p0_bpmp_cache_line_status(void *opaque)
{
    struct exo_p0_bpmp_cache_line_wait *wait = opaque;
    uint32_t config = wait->ops->config(wait->context);
    uint32_t events = wait->ops->events(wait->context);
    return exo_p0_bpmp_cache_sample(config, events, wait->enabled,
        wait->done, wait->error);
}

static inline enum exo_p0_wait_result exo_p0_bpmp_cache_line_result(
    struct exo_p0_bpmp_cache_line_receipt *receipt,
    enum exo_p0_wait_result result,
    enum exo_p0_bpmp_cache_line_failure failure)
{
    if (receipt) {
        receipt->result = (uint32_t)result;
        receipt->failure = (uint32_t)failure;
    }
    return result;
}

static inline enum exo_p0_bpmp_cache_line_failure
exo_p0_bpmp_cache_line_final_clear(
    const struct exo_p0_bpmp_cache_line_ops *ops, void *context,
    uint32_t terminal, struct exo_p0_bpmp_cache_line_receipt *receipt)
{
    ops->clear(context, terminal);
    ++receipt->clear_count;
    receipt->flags |= EXO_P0_BPMP_LINE_FINAL_CLEAR_ATTEMPTED;
    receipt->post_clear_events = ops->events(context);
    if (receipt->post_clear_events == UINT32_MAX)
        return EXO_P0_BPMP_LINE_FAILURE_FINAL_CLEAR_READ;
    if (receipt->post_clear_events & terminal)
        return EXO_P0_BPMP_LINE_FAILURE_FINAL_CLEAR_STUCK;
    receipt->flags |= EXO_P0_BPMP_LINE_FINAL_CLEAR_VERIFIED;
    return EXO_P0_BPMP_LINE_FAILURE_NONE;
}

static inline enum exo_p0_wait_result
exo_p0_bpmp_cache_line_fail_after_clear(
    const struct exo_p0_bpmp_cache_line_ops *ops, void *context,
    uint32_t terminal, struct exo_p0_bpmp_cache_line_receipt *receipt,
    enum exo_p0_bpmp_cache_line_failure failure)
{
    enum exo_p0_bpmp_cache_line_failure cleanup =
        exo_p0_bpmp_cache_line_final_clear(ops, context, terminal, receipt);
    return exo_p0_bpmp_cache_line_result(receipt, EXO_P0_WAIT_READ_FAULT,
        cleanup == EXO_P0_BPMP_LINE_FAILURE_NONE ? failure : cleanup);
}

/* Perform exactly BPMP INVALID_LINE for one 32-byte DRAM line. The request
 * never contains a way bitmap. A hardware adapter should provide address()
 * when BPMP_CACHE_MAINT_ADDR is readable; an exact readback is then required
 * both before and after the bounded transaction. Stale DONE/ERROR bits must
 * clear before the request. ERROR wins over DONE, and once the first clear is
 * attempted a final clear and its post-clear observation are issued on every
 * return path. A transaction cannot succeed unless that final clear is
 * observed to remove both terminal bits. */
static inline enum exo_p0_wait_result exo_p0_bpmp_cache_invalid_line_checked(
    const struct exo_p0_bpmp_cache_line_ops *ops, void *context,
    uint32_t address, uint32_t enabled, uint32_t done, uint32_t error,
    uint32_t budget_us, uint32_t max_reads,
    struct exo_p0_bpmp_cache_line_receipt *receipt)
{
    if (receipt) {
        *receipt = (struct exo_p0_bpmp_cache_line_receipt) {
            .requested_address = address,
            .initial_config = UINT32_MAX,
            .initial_events = UINT32_MAX,
            .armed_config = UINT32_MAX,
            .armed_events = UINT32_MAX,
            .observed_address = UINT32_MAX,
            .final_config = UINT32_MAX,
            .final_events = UINT32_MAX,
            .final_address = UINT32_MAX,
            .post_clear_events = UINT32_MAX,
            .request = EXO_P0_BPMP_CACHE_INVALID_LINE_REQUEST,
            .result = EXO_P0_WAIT_INVALID,
            .failure = EXO_P0_BPMP_LINE_FAILURE_ARGUMENT
        };
    }

    if (!receipt || !ops || !ops->clock || !ops->config || !ops->events ||
        !ops->clear || !ops->write_address || !ops->request || !enabled ||
        !done || !error || (done & error) || !budget_us ||
        budget_us > EXO_P0_BPMP_CACHE_LINE_MAX_BUDGET_US || !max_reads ||
        max_reads > UINT32_C(1048576))
        return exo_p0_bpmp_cache_line_result(receipt, EXO_P0_WAIT_INVALID,
            EXO_P0_BPMP_LINE_FAILURE_ARGUMENT);
    if (address < EXO_P0_BPMP_CACHE_DRAM_START)
        return exo_p0_bpmp_cache_line_result(receipt, EXO_P0_WAIT_INVALID,
            EXO_P0_BPMP_LINE_FAILURE_NON_DRAM);
    if (address & (EXO_P0_BPMP_CACHE_LINE_BYTES - UINT32_C(1)))
        return exo_p0_bpmp_cache_line_result(receipt, EXO_P0_WAIT_INVALID,
            EXO_P0_BPMP_LINE_FAILURE_ALIGNMENT);

    uint32_t config = ops->config(context);
    uint32_t events = ops->events(context);
    receipt->initial_config = config;
    receipt->initial_events = events;
    if (config == UINT32_MAX || events == UINT32_MAX || !(config & enabled))
        return exo_p0_bpmp_cache_line_result(receipt, EXO_P0_WAIT_READ_FAULT,
            EXO_P0_BPMP_LINE_FAILURE_INITIAL_READ);
    receipt->flags |= EXO_P0_BPMP_LINE_INITIAL_READ;

    const uint32_t terminal = done | error;
    ops->clear(context, terminal);
    ++receipt->clear_count;
    receipt->flags |= EXO_P0_BPMP_LINE_INITIAL_CLEAR;

    config = ops->config(context);
    events = ops->events(context);
    receipt->armed_config = config;
    receipt->armed_events = events;
    if (config == UINT32_MAX || events == UINT32_MAX ||
        !(config & enabled)) {
        return exo_p0_bpmp_cache_line_fail_after_clear(ops, context,
            terminal, receipt, EXO_P0_BPMP_LINE_FAILURE_ARMED_READ);
    }
    if (events & terminal) {
        return exo_p0_bpmp_cache_line_fail_after_clear(ops, context,
            terminal, receipt, EXO_P0_BPMP_LINE_FAILURE_STALE_TERMINAL);
    }
    receipt->flags |= EXO_P0_BPMP_LINE_ARMED_READ;

    ops->write_address(context, address);
    receipt->flags |= EXO_P0_BPMP_LINE_ADDRESS_WRITTEN;
    if (ops->address) {
        receipt->flags |= EXO_P0_BPMP_LINE_READBACK_SUPPORTED;
        receipt->observed_address = ops->address(context);
        if (receipt->observed_address == UINT32_MAX) {
            return exo_p0_bpmp_cache_line_fail_after_clear(ops, context,
                terminal, receipt, EXO_P0_BPMP_LINE_FAILURE_ADDRESS_READ);
        }
        if (receipt->observed_address != address) {
            return exo_p0_bpmp_cache_line_fail_after_clear(ops, context,
                terminal, receipt,
                EXO_P0_BPMP_LINE_FAILURE_ADDRESS_MISMATCH);
        }
        receipt->flags |= EXO_P0_BPMP_LINE_ADDRESS_MATCHED;
    }

    ops->request(context, EXO_P0_BPMP_CACHE_INVALID_LINE_REQUEST);
    receipt->flags |= EXO_P0_BPMP_LINE_REQUEST_ISSUED;
    struct exo_p0_bpmp_cache_line_wait wait = {
        .ops = ops,
        .context = context,
        .enabled = enabled,
        .done = done,
        .error = error
    };
    enum exo_p0_wait_result result = exo_p0_wait_bounded(
        exo_p0_bpmp_cache_line_clock, exo_p0_bpmp_cache_line_status, &wait,
        budget_us, max_reads);

    receipt->final_config = ops->config(context);
    receipt->final_events = ops->events(context);
    if (ops->address)
        receipt->final_address = ops->address(context);
    receipt->flags |= EXO_P0_BPMP_LINE_FINAL_READ;
    enum exo_p0_bpmp_cache_line_failure cleanup =
        exo_p0_bpmp_cache_line_final_clear(ops, context, terminal, receipt);
    if (cleanup != EXO_P0_BPMP_LINE_FAILURE_NONE)
        return exo_p0_bpmp_cache_line_result(receipt,
            EXO_P0_WAIT_READ_FAULT, cleanup);

    if (receipt->final_config == UINT32_MAX ||
        receipt->final_events == UINT32_MAX ||
        !(receipt->final_config & enabled))
        return exo_p0_bpmp_cache_line_result(receipt, EXO_P0_WAIT_READ_FAULT,
            EXO_P0_BPMP_LINE_FAILURE_FINAL_READ);
    if (receipt->final_events & error)
        return exo_p0_bpmp_cache_line_result(receipt, EXO_P0_WAIT_READ_FAULT,
            EXO_P0_BPMP_LINE_FAILURE_TERMINAL_ERROR);
    if (ops->address) {
        if (receipt->final_address == UINT32_MAX)
            return exo_p0_bpmp_cache_line_result(receipt,
                EXO_P0_WAIT_READ_FAULT,
                EXO_P0_BPMP_LINE_FAILURE_FINAL_ADDRESS_READ);
        if (receipt->final_address != address)
            return exo_p0_bpmp_cache_line_result(receipt,
                EXO_P0_WAIT_READ_FAULT,
                EXO_P0_BPMP_LINE_FAILURE_FINAL_ADDRESS_MISMATCH);
        receipt->flags |= EXO_P0_BPMP_LINE_FINAL_ADDRESS_MATCHED;
    }
    if (result == EXO_P0_WAIT_READY && !(receipt->final_events & done))
        return exo_p0_bpmp_cache_line_result(receipt, EXO_P0_WAIT_READ_FAULT,
            EXO_P0_BPMP_LINE_FAILURE_DONE_MISSING);
    return exo_p0_bpmp_cache_line_result(receipt, result,
        result == EXO_P0_WAIT_READY ? EXO_P0_BPMP_LINE_FAILURE_NONE :
        EXO_P0_BPMP_LINE_FAILURE_WAIT);
}
#endif
