/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../exoboot/remote/linux_direct14_ticket.h"

struct mock_ticket {
    uint64_t next_generation, physical_generation;
    unsigned begin_calls, current_calls, end_calls;
    int begin_result, current_result, end_result;
};

static int mock_begin(void *opaque, uint64_t *generation)
{
    struct mock_ticket *mock = opaque;
    ++mock->begin_calls;
    if (mock->begin_result > 0) {
        mock->physical_generation = ++mock->next_generation;
        *generation = mock->physical_generation;
    }
    return mock->begin_result;
}

static int mock_current(void *opaque, uint64_t generation)
{
    struct mock_ticket *mock = opaque;
    ++mock->current_calls;
    return mock->current_result && generation &&
        generation == mock->physical_generation;
}

static int mock_end(void *opaque, uint64_t generation)
{
    struct mock_ticket *mock = opaque;
    ++mock->end_calls;
    if (!mock->end_result || generation != mock->physical_generation)
        return 0;
    /* Model the target adapter: clear only after confirmed provider end. */
    mock->physical_generation = 0;
    return 1;
}

static struct linux_direct14_ticket_ops ops(struct mock_ticket *mock)
{
    const struct linux_direct14_ticket_ops result = {
        mock_begin, mock_current, mock_end, mock
    };
    return result;
}

int main(void)
{
    struct linux_direct14_ticket ticket = { 0 };
    struct mock_ticket mock = {
        .next_generation = 40,
        .begin_result = 0,
        .current_result = 1,
        .end_result = 1
    };
    struct linux_direct14_ticket_ops storage = ops(&mock);

    assert(linux_direct14_ticket_empty(&ticket));
    assert(linux_direct14_ticket_begin(&ticket, &storage) == 0);
    assert(linux_direct14_ticket_empty(&ticket));
    assert(mock.begin_calls == 1 && !mock.current_calls && !mock.end_calls);

    mock.begin_result = -1;
    assert(linux_direct14_ticket_begin(&ticket, &storage) == -1);
    assert(linux_direct14_ticket_uncertain(&ticket));
    assert(!ticket.generation && !mock.physical_generation);
    assert(linux_direct14_ticket_begin(&ticket, &storage) == -1);
    assert(mock.begin_calls == 2);

    memset(&ticket, 0, sizeof ticket);
    mock.begin_result = 1;
    mock.current_result = 0;
    assert(linux_direct14_ticket_begin(&ticket, &storage) == -1);
    assert(linux_direct14_ticket_uncertain(&ticket));
    assert(ticket.generation == 41 && mock.physical_generation == 41);
    assert(!linux_direct14_ticket_end(&ticket, &storage));
    assert(!mock.end_calls && mock.physical_generation == 41);

    memset(&ticket, 0, sizeof ticket);
    mock.physical_generation = 0;
    mock.current_result = 1;
    assert(linux_direct14_ticket_begin(&ticket, &storage) == 1);
    assert(ticket.generation == 42 && mock.physical_generation == 42);
    unsigned begin_calls = mock.begin_calls;
    assert(linux_direct14_ticket_begin(&ticket, &storage) == 0);
    assert(mock.begin_calls == begin_calls);
    assert(linux_direct14_ticket_current(&ticket, &storage));

    mock.end_result = 0;
    assert(!linux_direct14_ticket_end(&ticket, &storage));
    assert(linux_direct14_ticket_uncertain(&ticket));
    assert(ticket.generation == 42 && mock.physical_generation == 42);
    assert(mock.end_calls == 1);

    memset(&ticket, 0, sizeof ticket);
    mock.physical_generation = 0;
    mock.end_result = 1;
    assert(linux_direct14_ticket_begin(&ticket, &storage) == 1);
    assert(ticket.generation == 43 && mock.physical_generation == 43);
    assert(linux_direct14_ticket_end(&ticket, &storage));
    assert(linux_direct14_ticket_empty(&ticket));
    assert(!mock.physical_generation && mock.end_calls == 2);
    assert(!linux_direct14_ticket_end(&ticket, &storage));
    assert(mock.end_calls == 2);

    memset(&ticket, 0, sizeof ticket);
    mock.current_result = 1;
    assert(linux_direct14_ticket_begin(&ticket, &storage) == 1);
    assert(ticket.generation == 44 && mock.physical_generation == 44);
    mock.physical_generation = 99; /* Stale token / replaced identity. */
    assert(!linux_direct14_ticket_current(&ticket, &storage));
    assert(linux_direct14_ticket_uncertain(&ticket));
    assert(ticket.generation == 44 && mock.physical_generation == 99);
    assert(!linux_direct14_ticket_end(&ticket, &storage));

    memset(&ticket, 0, sizeof ticket);
    mock.physical_generation = 0;
    mock.current_result = 0;
    assert(linux_direct14_ticket_begin(&ticket, &storage) == -1);
    assert(ticket.generation == 45 && mock.physical_generation == 45);
    assert(!linux_direct14_ticket_current(&ticket, &storage));
    assert(!linux_direct14_ticket_end(&ticket, &storage));
    assert(mock.physical_generation == 45);

    struct linux_direct14_ticket malformed = { 0 };
    struct mock_ticket bad_provider = {
        .next_generation = 100,
        .begin_result = 2,
        .current_result = 1,
        .end_result = 1
    };
    struct linux_direct14_ticket_ops bad_storage = ops(&bad_provider);
    assert(linux_direct14_ticket_begin(&malformed, &bad_storage) == -1);
    assert(linux_direct14_ticket_uncertain(&malformed));
    assert(malformed.generation == 101 &&
        bad_provider.physical_generation == 101);

    malformed = (struct linux_direct14_ticket){
        .generation = 7, .state = LINUX_DIRECT14_TICKET_EMPTY
    };
    assert(linux_direct14_ticket_begin(&malformed, &bad_storage) == -1);
    assert(linux_direct14_ticket_uncertain(&malformed));

    puts("profile14 target SD ticket failure injection: PASS");
    return 0;
}
