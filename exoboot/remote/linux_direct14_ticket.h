/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT14_TICKET_H
#define EXOBOOT_LINUX_DIRECT14_TICKET_H

#include <stdint.h>

enum linux_direct14_ticket_state {
    LINUX_DIRECT14_TICKET_EMPTY = 0,
    LINUX_DIRECT14_TICKET_HELD = 1,
    LINUX_DIRECT14_TICKET_UNCERTAIN = 2
};

/* Provider-neutral lifetime state. The target adapter retains its physical
 * sd_fat_ticket separately; both generations are cleared only after a
 * confirmed provider end. */
struct linux_direct14_ticket {
    uint64_t generation;
    uint32_t state;
};

struct linux_direct14_ticket_ops {
    int (*begin)(void *context, uint64_t *generation);
    int (*current)(void *context, uint64_t generation);
    int (*end)(void *context, uint64_t generation);
    void *context;
};

static inline int linux_direct14_ticket_ops_valid(
    const struct linux_direct14_ticket_ops *ops)
{
    return ops && ops->begin && ops->current && ops->end;
}

static inline int linux_direct14_ticket_empty(
    const struct linux_direct14_ticket *ticket)
{
    return ticket && ticket->state == LINUX_DIRECT14_TICKET_EMPTY &&
        !ticket->generation;
}

static inline int linux_direct14_ticket_uncertain(
    const struct linux_direct14_ticket *ticket)
{
    return !ticket || ticket->state == LINUX_DIRECT14_TICKET_UNCERTAIN;
}

/* Return 1 acquired, 0 clean busy/duplicate, -1 quarantined. */
static inline int linux_direct14_ticket_begin(
    struct linux_direct14_ticket *ticket,
    const struct linux_direct14_ticket_ops *ops)
{
    if (!ticket || !linux_direct14_ticket_ops_valid(ops)) {
        if (ticket)
            ticket->state = LINUX_DIRECT14_TICKET_UNCERTAIN;
        return -1;
    }
    if (linux_direct14_ticket_uncertain(ticket))
        return -1;
    if (ticket->state == LINUX_DIRECT14_TICKET_HELD &&
        ticket->generation)
        return 0;
    if (!linux_direct14_ticket_empty(ticket)) {
        ticket->state = LINUX_DIRECT14_TICKET_UNCERTAIN;
        return -1;
    }

    uint64_t generation = 0;
    int result = ops->begin(ops->context, &generation);
    if (result < 0 || result > 1 || (result == 0 && generation) ||
        (result > 0 && !generation)) {
        ticket->generation = generation;
        ticket->state = LINUX_DIRECT14_TICKET_UNCERTAIN;
        return -1;
    }
    if (!result)
        return 0;

    ticket->generation = generation;
    ticket->state = LINUX_DIRECT14_TICKET_HELD;
    if (!ops->current(ops->context, generation)) {
        ticket->state = LINUX_DIRECT14_TICKET_UNCERTAIN;
        return -1;
    }
    return 1;
}

/* A failed observation permanently poisons this ticket. */
static inline int linux_direct14_ticket_current(
    struct linux_direct14_ticket *ticket,
    const struct linux_direct14_ticket_ops *ops)
{
    if (!ticket || ticket->state != LINUX_DIRECT14_TICKET_HELD ||
        !ticket->generation)
        return 0;
    if (!linux_direct14_ticket_ops_valid(ops)) {
        ticket->state = LINUX_DIRECT14_TICKET_UNCERTAIN;
        return 0;
    }
    if (!ops->current(ops->context, ticket->generation)) {
        ticket->state = LINUX_DIRECT14_TICKET_UNCERTAIN;
        return 0;
    }
    return 1;
}

/* A failed current/end retains generation and latches UNCERTAIN. */
static inline int linux_direct14_ticket_end(
    struct linux_direct14_ticket *ticket,
    const struct linux_direct14_ticket_ops *ops)
{
    if (!linux_direct14_ticket_current(ticket, ops))
        return 0;
    if (!ops->end(ops->context, ticket->generation)) {
        ticket->state = LINUX_DIRECT14_TICKET_UNCERTAIN;
        return 0;
    }
    ticket->generation = 0;
    ticket->state = LINUX_DIRECT14_TICKET_EMPTY;
    return 1;
}

#endif
