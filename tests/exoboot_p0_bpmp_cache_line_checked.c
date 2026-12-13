/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdint.h>
#include <stdio.h>
#include "../exoboot/core/p0_bpmp_cache_line_checked.h"

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

enum { ENABLED = 1, DONE = 2, ERROR = 4 };
enum mode { COMPLETE, FAIL, PENDING };

struct mock {
    uint32_t now;
    uint32_t config;
    uint32_t events;
    uint32_t address;
    uint32_t request;
    unsigned config_reads;
    unsigned event_reads;
    unsigned address_reads;
    unsigned address_writes;
    unsigned clears;
    unsigned requests;
    unsigned config_fault_at;
    unsigned event_fault_at;
    unsigned address_fault_at;
    unsigned address_mismatch_at;
    unsigned drop_done_at;
    unsigned stuck_clear_at;
    enum mode mode;
    int stopped_clock;
    int stuck_clear;
    int disable_on_clear;
};

static uint32_t tick(void *opaque)
{
    struct mock *mock = opaque;
    uint32_t now = mock->now;
    if (!mock->stopped_clock)
        ++mock->now;
    return now;
}

static uint32_t config(void *opaque)
{
    struct mock *mock = opaque;
    ++mock->config_reads;
    if (mock->config_fault_at == mock->config_reads)
        return UINT32_MAX;
    return mock->config;
}

static uint32_t events(void *opaque)
{
    struct mock *mock = opaque;
    ++mock->event_reads;
    if (mock->event_fault_at == mock->event_reads)
        return UINT32_MAX;
    if (mock->drop_done_at == mock->event_reads)
        return mock->events & ~DONE;
    return mock->events;
}

static uint32_t address(void *opaque)
{
    struct mock *mock = opaque;
    ++mock->address_reads;
    if (mock->address_fault_at == mock->address_reads)
        return UINT32_MAX;
    if (mock->address_mismatch_at == mock->address_reads)
        return mock->address + EXO_P0_BPMP_CACHE_LINE_BYTES;
    return mock->address;
}

static void clear(void *opaque, uint32_t mask)
{
    struct mock *mock = opaque;
    ++mock->clears;
    if (!mock->stuck_clear && mock->stuck_clear_at != mock->clears)
        mock->events &= ~mask;
    if (mock->disable_on_clear && mock->clears == 1)
        mock->config = 0;
}

static void write_address(void *opaque, uint32_t value)
{
    struct mock *mock = opaque;
    ++mock->address_writes;
    mock->address = value;
}

static void request(void *opaque, uint32_t value)
{
    struct mock *mock = opaque;
    ++mock->requests;
    mock->request = value;
    mock->events = mock->mode == COMPLETE ? DONE :
        mock->mode == FAIL ? DONE | ERROR : 0;
}

static const struct exo_p0_bpmp_cache_line_ops ops = {
    tick, config, events, address, clear, write_address, request
};

static const struct exo_p0_bpmp_cache_line_ops ops_without_readback = {
    tick, config, events, 0, clear, write_address, request
};

static enum exo_p0_wait_result run_ops(
    const struct exo_p0_bpmp_cache_line_ops *selected_ops,
    struct mock *mock, uint32_t line, uint32_t budget, uint32_t reads,
    struct exo_p0_bpmp_cache_line_receipt *receipt)
{
    return exo_p0_bpmp_cache_invalid_line_checked(selected_ops, mock, line,
        ENABLED, DONE, ERROR, budget, reads, receipt);
}

static enum exo_p0_wait_result run(struct mock *mock, uint32_t line,
    uint32_t budget, uint32_t reads,
    struct exo_p0_bpmp_cache_line_receipt *receipt)
{
    return run_ops(&ops, mock, line, budget, reads, receipt);
}

int main(void)
{
    const uint32_t line = UINT32_C(0xb0201220);
    struct exo_p0_bpmp_cache_line_receipt receipt;
    struct mock mock = {
        .config = ENABLED,
        .events = DONE | ERROR,
        .mode = COMPLETE
    };

    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READY);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_NONE);
    CHECK(receipt.requested_address == line &&
        receipt.observed_address == line && receipt.final_address == line);
    CHECK(receipt.initial_events == (DONE | ERROR) &&
        receipt.armed_events == 0 && receipt.final_events == DONE &&
        receipt.post_clear_events == 0);
    CHECK(receipt.clear_count == 2 && mock.clears == 2 &&
        mock.address_writes == 1 && mock.requests == 1);
    CHECK(mock.request == EXO_P0_BPMP_CACHE_INVALID_LINE_REQUEST);
    CHECK((mock.request & UINT32_C(0xffffff00)) == 0);
    CHECK(receipt.flags == (EXO_P0_BPMP_LINE_INITIAL_READ |
        EXO_P0_BPMP_LINE_INITIAL_CLEAR | EXO_P0_BPMP_LINE_ARMED_READ |
        EXO_P0_BPMP_LINE_ADDRESS_WRITTEN |
        EXO_P0_BPMP_LINE_READBACK_SUPPORTED |
        EXO_P0_BPMP_LINE_ADDRESS_MATCHED |
        EXO_P0_BPMP_LINE_REQUEST_ISSUED |
        EXO_P0_BPMP_LINE_FINAL_READ |
        EXO_P0_BPMP_LINE_FINAL_ADDRESS_MATCHED |
        EXO_P0_BPMP_LINE_FINAL_CLEAR_ATTEMPTED |
        EXO_P0_BPMP_LINE_FINAL_CLEAR_VERIFIED));
    CHECK(mock.events == 0);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE };
    CHECK(run_ops(&ops_without_readback, &mock, line, 20, 20, &receipt) ==
        EXO_P0_WAIT_READY);
    CHECK(!(receipt.flags & EXO_P0_BPMP_LINE_READBACK_SUPPORTED));
    CHECK(receipt.observed_address == UINT32_MAX &&
        receipt.final_address == UINT32_MAX);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE };
    CHECK(run(&mock, line + 1, 20, 20, &receipt) == EXO_P0_WAIT_INVALID);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_ALIGNMENT);
    CHECK(!mock.clears && !mock.address_writes && !mock.requests);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE };
    CHECK(run(&mock, UINT32_C(0x7fffffe0), 20, 20, &receipt) ==
        EXO_P0_WAIT_INVALID);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_NON_DRAM);
    CHECK(!mock.clears && !mock.address_writes && !mock.requests);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE,
        .config_fault_at = 1 };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_INITIAL_READ);
    CHECK(!mock.clears && !mock.requests);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE,
        .event_fault_at = 1 };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_INITIAL_READ);
    CHECK(!mock.clears && !mock.requests);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE,
        .config_fault_at = 2 };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_ARMED_READ);
    CHECK(receipt.clear_count == 2 && !mock.requests);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE,
        .event_fault_at = 2 };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_ARMED_READ);
    CHECK(receipt.clear_count == 2 && !mock.requests);

    mock = (struct mock){ .config = ENABLED, .events = DONE,
        .mode = COMPLETE, .stuck_clear_at = 1 };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_STALE_TERMINAL);
    CHECK(receipt.clear_count == 2 && mock.clears == 2 && !mock.requests);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE,
        .disable_on_clear = 1 };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_ARMED_READ);
    CHECK(receipt.clear_count == 2 && !mock.requests);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE,
        .address_fault_at = 1 };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_ADDRESS_READ);
    CHECK(receipt.clear_count == 2 && mock.address_writes == 1 &&
        !mock.requests);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE,
        .address_mismatch_at = 1 };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_ADDRESS_MISMATCH);
    CHECK(receipt.clear_count == 2 && !mock.requests);

    mock = (struct mock){ .config = ENABLED, .mode = FAIL };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_TERMINAL_ERROR);
    CHECK(receipt.final_events == (DONE | ERROR));
    CHECK(receipt.post_clear_events == 0 && receipt.clear_count == 2 &&
        mock.requests == 1 && mock.events == 0);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE,
        .stuck_clear_at = 2 };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_FINAL_CLEAR_STUCK);
    CHECK(receipt.final_events == DONE && receipt.post_clear_events == DONE);
    CHECK((receipt.flags & EXO_P0_BPMP_LINE_FINAL_CLEAR_ATTEMPTED) != 0);
    CHECK((receipt.flags & EXO_P0_BPMP_LINE_FINAL_CLEAR_VERIFIED) == 0);
    CHECK(receipt.clear_count == 2 && mock.requests == 1 &&
        mock.events == DONE);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE,
        .event_fault_at = 5 };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_FINAL_CLEAR_READ);
    CHECK(receipt.post_clear_events == UINT32_MAX);
    CHECK((receipt.flags & EXO_P0_BPMP_LINE_FINAL_CLEAR_ATTEMPTED) != 0);
    CHECK((receipt.flags & EXO_P0_BPMP_LINE_FINAL_CLEAR_VERIFIED) == 0);
    CHECK(receipt.clear_count == 2 && mock.requests == 1 &&
        mock.events == 0);

    mock = (struct mock){ .config = ENABLED, .mode = PENDING };
    CHECK(run(&mock, line, 4, 20, &receipt) == EXO_P0_WAIT_DEADLINE);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_WAIT);
    CHECK(receipt.clear_count == 2 && mock.requests == 1);

    mock = (struct mock){ .config = ENABLED, .mode = PENDING,
        .stopped_clock = 1 };
    CHECK(run(&mock, line, 20, 3, &receipt) == EXO_P0_WAIT_POLL_LIMIT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_WAIT);
    CHECK(receipt.clear_count == 2 && mock.requests == 1);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE,
        .address_mismatch_at = 2 };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure ==
        EXO_P0_BPMP_LINE_FAILURE_FINAL_ADDRESS_MISMATCH);
    CHECK(receipt.clear_count == 2 && mock.requests == 1);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE,
        .config_fault_at = 4 };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_FINAL_READ);
    CHECK(receipt.clear_count == 2 && mock.requests == 1);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE,
        .event_fault_at = 4 };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_FINAL_READ);
    CHECK(receipt.clear_count == 2 && mock.requests == 1);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE,
        .address_fault_at = 2 };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_FINAL_ADDRESS_READ);
    CHECK(receipt.clear_count == 2 && mock.requests == 1);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE,
        .drop_done_at = 4 };
    CHECK(run(&mock, line, 20, 20, &receipt) == EXO_P0_WAIT_READ_FAULT);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_DONE_MISSING);
    CHECK(receipt.clear_count == 2 && mock.requests == 1);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE };
    CHECK(run(&mock, line, EXO_P0_BPMP_CACHE_LINE_MAX_BUDGET_US + 1,
        20, &receipt) == EXO_P0_WAIT_INVALID);
    CHECK(receipt.failure == EXO_P0_BPMP_LINE_FAILURE_ARGUMENT);
    CHECK(!mock.clears && !mock.requests);

    CHECK(exo_p0_bpmp_cache_invalid_line_checked(0, &mock, line, ENABLED,
        DONE, ERROR, 20, 20, &receipt) == EXO_P0_WAIT_INVALID);
    CHECK(exo_p0_bpmp_cache_invalid_line_checked(&ops, &mock, line, ENABLED,
        DONE, ERROR, 20, 20, 0) == EXO_P0_WAIT_INVALID);
    CHECK(exo_p0_bpmp_cache_invalid_line_checked(&ops, &mock, line, ENABLED,
        DONE, DONE, 20, 20, &receipt) == EXO_P0_WAIT_INVALID);
    CHECK(exo_p0_bpmp_cache_invalid_line_checked(&ops, &mock, line, ENABLED,
        DONE, ERROR, 0, 20, &receipt) == EXO_P0_WAIT_INVALID);
    CHECK(exo_p0_bpmp_cache_invalid_line_checked(&ops, &mock, line, ENABLED,
        DONE, ERROR, 20, 0, &receipt) == EXO_P0_WAIT_INVALID);

    puts("P0 BPMP INVALID_LINE: exact address, bounded wait, receipt and final clear PASS");
    return 0;
}
