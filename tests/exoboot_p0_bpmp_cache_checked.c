/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdint.h>
#include <stdio.h>
#include "../exoboot/core/p0_bpmp_cache_checked.h"

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
enum { ENABLED = 1, DONE = 2, ERROR = 4, REQUEST = 0xf13 };
enum mode { COMPLETE, FAIL, PENDING };

struct mock {
    uint32_t now, config, events, request;
    unsigned clears, requests;
    enum mode mode;
    int stopped_clock, stuck_clear, disable_on_clear;
};

static uint32_t tick(void *opaque)
{
    struct mock *mock = opaque;
    uint32_t now = mock->now;
    if (!mock->stopped_clock)
        ++mock->now;
    return now;
}
static uint32_t config(void *opaque) { return ((struct mock *)opaque)->config; }
static uint32_t events(void *opaque) { return ((struct mock *)opaque)->events; }
static void clear(void *opaque, uint32_t mask)
{
    struct mock *mock = opaque;
    ++mock->clears;
    if (!mock->stuck_clear)
        mock->events &= ~mask;
    if (mock->disable_on_clear && mock->clears == 1)
        mock->config = 0;
}
static void request(void *opaque, uint32_t value)
{
    struct mock *mock = opaque;
    ++mock->requests;
    mock->request = value;
    mock->events = mock->mode == COMPLETE ? DONE :
        mock->mode == FAIL ? DONE | ERROR : 0;
}
static const struct exo_p0_bpmp_cache_ops ops = {
    tick, config, events, clear, request
};

static enum exo_p0_wait_result run(struct mock *mock, uint32_t budget,
    uint32_t reads)
{
    return exo_p0_bpmp_cache_checked(&ops, mock, REQUEST, ENABLED,
        DONE, ERROR, budget, reads);
}

int main(void)
{
    struct mock mock = { .config = ENABLED, .events = DONE | ERROR,
        .mode = COMPLETE };
    CHECK(run(&mock, 20, 20) == EXO_P0_WAIT_READY);
    CHECK(mock.clears == 2 && mock.requests == 1 && mock.request == REQUEST &&
        mock.events == 0);

    mock = (struct mock){ .config = ENABLED, .events = DONE,
        .mode = COMPLETE, .stuck_clear = 1 };
    CHECK(run(&mock, 20, 20) == EXO_P0_WAIT_READ_FAULT);
    CHECK(mock.clears == 2 && !mock.requests);

    mock = (struct mock){ .config = ENABLED, .mode = COMPLETE,
        .disable_on_clear = 1 };
    CHECK(run(&mock, 20, 20) == EXO_P0_WAIT_READ_FAULT);
    CHECK(mock.clears == 2 && !mock.requests);

    mock = (struct mock){ .config = ENABLED, .mode = FAIL };
    CHECK(run(&mock, 20, 20) == EXO_P0_WAIT_READ_FAULT);
    CHECK(mock.clears == 2 && mock.requests == 1 && mock.events == 0);

    mock = (struct mock){ .config = ENABLED, .mode = PENDING };
    CHECK(run(&mock, 4, 20) == EXO_P0_WAIT_DEADLINE);
    CHECK(mock.clears == 2 && mock.requests == 1);

    mock = (struct mock){ .config = ENABLED, .mode = PENDING,
        .stopped_clock = 1 };
    CHECK(run(&mock, 20, 3) == EXO_P0_WAIT_POLL_LIMIT);
    CHECK(mock.clears == 2 && mock.requests == 1);

    mock = (struct mock){ .config = 0, .mode = COMPLETE };
    CHECK(run(&mock, 20, 20) == EXO_P0_WAIT_READ_FAULT);
    CHECK(!mock.clears && !mock.requests);
    mock = (struct mock){ .config = ENABLED, .events = UINT32_MAX,
        .mode = COMPLETE };
    CHECK(run(&mock, 20, 20) == EXO_P0_WAIT_READ_FAULT);
    CHECK(!mock.clears && !mock.requests);

    CHECK(exo_p0_bpmp_cache_checked(0, &mock, REQUEST, ENABLED, DONE,
        ERROR, 20, 20) == EXO_P0_WAIT_INVALID);
    CHECK(exo_p0_bpmp_cache_checked(&ops, &mock, 0, ENABLED, DONE,
        ERROR, 20, 20) == EXO_P0_WAIT_INVALID);
    CHECK(exo_p0_bpmp_cache_checked(&ops, &mock, REQUEST, ENABLED, DONE,
        DONE, 20, 20) == EXO_P0_WAIT_INVALID);
    CHECK(exo_p0_bpmp_cache_checked(&ops, &mock, REQUEST, ENABLED, DONE,
        ERROR, 0, 20) == EXO_P0_WAIT_INVALID);
    CHECK(exo_p0_bpmp_cache_checked(&ops, &mock, REQUEST, ENABLED, DONE,
        ERROR, 20, 0) == EXO_P0_WAIT_INVALID);

    puts("P0 BPMP checked cache: fresh event, exact request, bounded wait and final clear PASS");
    return 0;
}
