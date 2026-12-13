/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../exoboot/core/wdt4_tmr9_checked.h"

#define TEST_TICKS UINT32_C(2500000)
#define TEST_PTV (EXO_WDT4_TMR9_PTV_ENABLE | \
    EXO_WDT4_TMR9_PTV_PERIODIC | TEST_TICKS)

struct write_event {
    enum exo_wdt4_tmr9_register reg;
    uint32_t value;
};

struct mock {
    uint32_t ptv;
    uint32_t config;
    unsigned reads;
    unsigned writes;
    unsigned fail_read;
    unsigned fail_write;
    unsigned change_read;
    unsigned ignore_write;
    struct write_event events[8];
};

static int mock_read(void *context, enum exo_wdt4_tmr9_register reg,
    uint32_t *value)
{
    struct mock *mock = context;
    ++mock->reads;
    if (mock->reads == mock->fail_read)
        return 0;
    if (reg == EXO_WDT4_TMR9_REG_PTV)
        *value = mock->ptv;
    else if (reg == EXO_WDT4_TMR9_REG_CONFIG)
        *value = mock->config;
    else
        return 0;
    if (mock->reads == mock->change_read)
        *value ^= UINT32_C(1);
    return 1;
}

static int mock_write(void *context, enum exo_wdt4_tmr9_register reg,
    uint32_t value)
{
    struct mock *mock = context;
    ++mock->writes;
    assert(mock->writes <= sizeof mock->events / sizeof mock->events[0]);
    mock->events[mock->writes - 1] = (struct write_event) { reg, value };
    if (mock->writes == mock->fail_write)
        return 0;
    if (mock->writes == mock->ignore_write)
        return 1;
    if (reg == EXO_WDT4_TMR9_REG_PTV)
        mock->ptv = value;
    else if (reg == EXO_WDT4_TMR9_REG_CONFIG)
        mock->config = value;
    return 1;
}

static const struct exo_wdt4_tmr9_ops ops = { mock_read, mock_write };

static void expect_event(const struct mock *mock, unsigned index,
    enum exo_wdt4_tmr9_register reg, uint32_t value)
{
    assert(index < mock->writes);
    assert(mock->events[index].reg == reg);
    assert(mock->events[index].value == value);
}

static void exact_sequence(void)
{
    /* Matches the read-only live receipt after the legacy FIQ watchdog was
     * stopped: PTV is idle while CONFIG retains its previous route. */
    struct mock mock = { .config = EXO_WDT4_TMR9_CONFIG_FIQ };
    struct exo_wdt4_tmr9_receipt arm;
    assert(exo_wdt4_tmr9_arm_checked(&ops, &mock, TEST_TICKS, &arm) ==
        EXO_WDT4_TMR9_OK);
    assert(arm.result == EXO_WDT4_TMR9_OK &&
        arm.failure == EXO_WDT4_TMR9_FAILURE_NONE);
    assert(arm.expected_ptv == TEST_PTV &&
        arm.expected_config == EXO_WDT4_TMR9_CONFIG_PMCRESET);
    assert(!arm.initial_ptv &&
        arm.initial_config == EXO_WDT4_TMR9_CONFIG_FIQ &&
        arm.final_ptv == TEST_PTV &&
        arm.final_config == EXO_WDT4_TMR9_CONFIG_PMCRESET);
    assert(arm.read_count == 2 * EXO_WDT4_TMR9_OBSERVE_READS &&
        arm.write_count == 4 && mock.reads == arm.read_count &&
        mock.writes == arm.write_count);
    assert(arm.flags == (EXO_WDT4_TMR9_INITIAL_OBSERVED |
        EXO_WDT4_TMR9_UNLOCK_ATTEMPTED | EXO_WDT4_TMR9_PTV_ATTEMPTED |
        EXO_WDT4_TMR9_CONFIG_ATTEMPTED | EXO_WDT4_TMR9_START_ATTEMPTED |
        EXO_WDT4_TMR9_FINAL_OBSERVED |
        EXO_WDT4_TMR9_PROGRAMMING_MATCHED));
    expect_event(&mock, 0, EXO_WDT4_TMR9_REG_UNLOCK,
        EXO_WDT4_TMR9_UNLOCK_MAGIC);
    expect_event(&mock, 1, EXO_WDT4_TMR9_REG_PTV, TEST_PTV);
    expect_event(&mock, 2, EXO_WDT4_TMR9_REG_CONFIG,
        EXO_WDT4_TMR9_CONFIG_PMCRESET);
    expect_event(&mock, 3, EXO_WDT4_TMR9_REG_COMMAND,
        EXO_WDT4_TMR9_COMMAND_START);

    mock.reads = mock.writes = 0;
    memset(mock.events, 0, sizeof mock.events);
    struct exo_wdt4_tmr9_receipt stop;
    assert(exo_wdt4_tmr9_stop_checked(&ops, &mock, TEST_TICKS, &stop) ==
        EXO_WDT4_TMR9_OK);
    assert(stop.result == EXO_WDT4_TMR9_OK &&
        stop.failure == EXO_WDT4_TMR9_FAILURE_NONE);
    assert(stop.initial_ptv == TEST_PTV &&
        stop.initial_config == EXO_WDT4_TMR9_CONFIG_PMCRESET &&
        !stop.final_ptv &&
        stop.final_config == EXO_WDT4_TMR9_CONFIG_PMCRESET);
    assert(stop.read_count == 2 * EXO_WDT4_TMR9_OBSERVE_READS &&
        stop.write_count == 5 && mock.reads == stop.read_count &&
        mock.writes == stop.write_count);
    assert(stop.flags == (EXO_WDT4_TMR9_INITIAL_OBSERVED |
        EXO_WDT4_TMR9_PTV_ATTEMPTED | EXO_WDT4_TMR9_UNLOCK_ATTEMPTED |
        EXO_WDT4_TMR9_START_ATTEMPTED | EXO_WDT4_TMR9_DISABLE_ATTEMPTED |
        EXO_WDT4_TMR9_CLEAR_ATTEMPTED |
        EXO_WDT4_TMR9_FINAL_OBSERVED |
        EXO_WDT4_TMR9_PROGRAMMING_MATCHED));
    expect_event(&mock, 0, EXO_WDT4_TMR9_REG_PTV, 0);
    expect_event(&mock, 1, EXO_WDT4_TMR9_REG_UNLOCK,
        EXO_WDT4_TMR9_UNLOCK_MAGIC);
    expect_event(&mock, 2, EXO_WDT4_TMR9_REG_COMMAND,
        EXO_WDT4_TMR9_COMMAND_START);
    expect_event(&mock, 3, EXO_WDT4_TMR9_REG_COMMAND,
        EXO_WDT4_TMR9_COMMAND_DISABLE);
    expect_event(&mock, 4, EXO_WDT4_TMR9_REG_PCR,
        EXO_WDT4_TMR9_INTERRUPT_CLEAR);
    puts("WDT4/TMR9 exact arm/stop register sequence: PASS");
}

static void argument_and_preflight_failures(void)
{
    struct mock mock = {0};
    struct exo_wdt4_tmr9_receipt receipt;
    const struct exo_wdt4_tmr9_ops no_read = { NULL, mock_write };
    const struct exo_wdt4_tmr9_ops no_write = { mock_read, NULL };
    assert(exo_wdt4_tmr9_dormant_identity(0, 0));
    assert(exo_wdt4_tmr9_dormant_identity(0,
        EXO_WDT4_TMR9_CONFIG_FIQ));
    assert(exo_wdt4_tmr9_dormant_identity(0,
        EXO_WDT4_TMR9_CONFIG_PMCRESET));
    assert(!exo_wdt4_tmr9_dormant_identity(1,
        EXO_WDT4_TMR9_CONFIG_FIQ));
    assert(!exo_wdt4_tmr9_dormant_identity(0, UINT32_C(0x2018)));
    assert(exo_wdt4_tmr9_arm_checked(NULL, &mock, TEST_TICKS, &receipt) ==
        EXO_WDT4_TMR9_INVALID);
    assert(exo_wdt4_tmr9_arm_checked(&ops, &mock, 0, &receipt) ==
        EXO_WDT4_TMR9_INVALID);
    assert(exo_wdt4_tmr9_arm_checked(&ops, &mock,
        EXO_WDT4_TMR9_TICKS_MAX + 1, &receipt) == EXO_WDT4_TMR9_INVALID);
    assert(exo_wdt4_tmr9_arm_checked(&ops, &mock, TEST_TICKS, NULL) ==
        EXO_WDT4_TMR9_INVALID);
    assert(exo_wdt4_tmr9_arm_checked(&no_read, &mock, TEST_TICKS, &receipt) ==
        EXO_WDT4_TMR9_INVALID);
    assert(exo_wdt4_tmr9_arm_checked(&no_write, &mock, TEST_TICKS, &receipt) ==
        EXO_WDT4_TMR9_INVALID);

    for (unsigned call = 1; call <= EXO_WDT4_TMR9_OBSERVE_READS; ++call) {
        mock = (struct mock) { .fail_read = call };
        assert(exo_wdt4_tmr9_arm_checked(&ops, &mock, TEST_TICKS,
            &receipt) == EXO_WDT4_TMR9_REFUSED);
        assert(receipt.failure == EXO_WDT4_TMR9_FAILURE_INITIAL_READ &&
            !receipt.write_count && mock.reads == call);
        mock = (struct mock) { .change_read = call };
        assert(exo_wdt4_tmr9_arm_checked(&ops, &mock, TEST_TICKS,
            &receipt) == EXO_WDT4_TMR9_REFUSED);
        assert(!receipt.write_count);
    }
    mock = (struct mock) { .ptv = 1 };
    assert(exo_wdt4_tmr9_arm_checked(&ops, &mock, TEST_TICKS, &receipt) ==
        EXO_WDT4_TMR9_REFUSED);
    assert(receipt.failure == EXO_WDT4_TMR9_FAILURE_INITIAL_STATE &&
        receipt.read_count == EXO_WDT4_TMR9_OBSERVE_READS &&
        !receipt.write_count);
    mock = (struct mock) { .config = UINT32_C(0x1234) };
    assert(exo_wdt4_tmr9_arm_checked(&ops, &mock, TEST_TICKS, &receipt) ==
        EXO_WDT4_TMR9_REFUSED);
    assert(!receipt.write_count);
    puts("WDT4/TMR9 invalid/preflight cases are mutation-free: PASS");
}

static void arm_uncertain_failures(void)
{
    static const enum exo_wdt4_tmr9_failure failures[] = {
        EXO_WDT4_TMR9_FAILURE_UNLOCK_WRITE,
        EXO_WDT4_TMR9_FAILURE_PTV_WRITE,
        EXO_WDT4_TMR9_FAILURE_CONFIG_WRITE,
        EXO_WDT4_TMR9_FAILURE_START_WRITE
    };
    struct exo_wdt4_tmr9_receipt receipt;
    for (unsigned write = 1; write <= 4; ++write) {
        struct mock mock = { .fail_write = write };
        assert(exo_wdt4_tmr9_arm_checked(&ops, &mock, TEST_TICKS,
            &receipt) == EXO_WDT4_TMR9_UNCERTAIN);
        assert(receipt.failure == failures[write - 1] &&
            receipt.write_count == write && mock.writes == write);
    }
    for (unsigned call = EXO_WDT4_TMR9_OBSERVE_READS + 1;
         call <= 2 * EXO_WDT4_TMR9_OBSERVE_READS; ++call) {
        struct mock mock = { .fail_read = call };
        assert(exo_wdt4_tmr9_arm_checked(&ops, &mock, TEST_TICKS,
            &receipt) == EXO_WDT4_TMR9_UNCERTAIN);
        assert(receipt.failure == EXO_WDT4_TMR9_FAILURE_FINAL_READ &&
            receipt.write_count == 4 && mock.reads == call);
    }
    struct mock ignored = { .ignore_write = 2 };
    assert(exo_wdt4_tmr9_arm_checked(&ops, &ignored, TEST_TICKS,
        &receipt) == EXO_WDT4_TMR9_UNCERTAIN);
    assert(receipt.failure == EXO_WDT4_TMR9_FAILURE_FINAL_STATE &&
        receipt.read_count == 2 * EXO_WDT4_TMR9_OBSERVE_READS &&
        receipt.write_count == 4);
    puts("WDT4/TMR9 arm mutation/readback failures quarantine: PASS");
}

static void stop_uncertain_failures(void)
{
    static const enum exo_wdt4_tmr9_failure failures[] = {
        EXO_WDT4_TMR9_FAILURE_PTV_WRITE,
        EXO_WDT4_TMR9_FAILURE_UNLOCK_WRITE,
        EXO_WDT4_TMR9_FAILURE_START_WRITE,
        EXO_WDT4_TMR9_FAILURE_DISABLE_WRITE,
        EXO_WDT4_TMR9_FAILURE_CLEAR_WRITE
    };
    struct exo_wdt4_tmr9_receipt receipt;
    for (unsigned call = 1; call <= EXO_WDT4_TMR9_OBSERVE_READS; ++call) {
        struct mock mock = {
            .ptv = TEST_PTV,
            .config = EXO_WDT4_TMR9_CONFIG_PMCRESET,
            .fail_read = call
        };
        assert(exo_wdt4_tmr9_stop_checked(&ops, &mock, TEST_TICKS,
            &receipt) == EXO_WDT4_TMR9_UNCERTAIN);
        assert(receipt.failure == EXO_WDT4_TMR9_FAILURE_INITIAL_READ &&
            !receipt.write_count);
    }
    struct mock wrong = {0};
    assert(exo_wdt4_tmr9_stop_checked(&ops, &wrong, TEST_TICKS,
        &receipt) == EXO_WDT4_TMR9_UNCERTAIN);
    assert(receipt.failure == EXO_WDT4_TMR9_FAILURE_INITIAL_STATE &&
        !receipt.write_count);

    for (unsigned write = 1; write <= 5; ++write) {
        struct mock mock = {
            .ptv = TEST_PTV,
            .config = EXO_WDT4_TMR9_CONFIG_PMCRESET,
            .fail_write = write
        };
        assert(exo_wdt4_tmr9_stop_checked(&ops, &mock, TEST_TICKS,
            &receipt) == EXO_WDT4_TMR9_UNCERTAIN);
        assert(receipt.failure == failures[write - 1] &&
            receipt.write_count == write && mock.writes == write);
    }
    for (unsigned call = EXO_WDT4_TMR9_OBSERVE_READS + 1;
         call <= 2 * EXO_WDT4_TMR9_OBSERVE_READS; ++call) {
        struct mock mock = {
            .ptv = TEST_PTV,
            .config = EXO_WDT4_TMR9_CONFIG_PMCRESET,
            .fail_read = call
        };
        assert(exo_wdt4_tmr9_stop_checked(&ops, &mock, TEST_TICKS,
            &receipt) == EXO_WDT4_TMR9_UNCERTAIN);
        assert(receipt.failure == EXO_WDT4_TMR9_FAILURE_FINAL_READ &&
            receipt.write_count == 5 && mock.reads == call);
    }
    struct mock ignored = {
        .ptv = TEST_PTV,
        .config = EXO_WDT4_TMR9_CONFIG_PMCRESET,
        .ignore_write = 1
    };
    assert(exo_wdt4_tmr9_stop_checked(&ops, &ignored, TEST_TICKS,
        &receipt) == EXO_WDT4_TMR9_UNCERTAIN);
    assert(receipt.failure == EXO_WDT4_TMR9_FAILURE_FINAL_STATE &&
        receipt.write_count == 5);
    puts("WDT4/TMR9 stop mismatch/failure remains uncertain: PASS");
}

int main(void)
{
    exact_sequence();
    argument_and_preflight_failures();
    arm_uncertain_failures();
    stop_uncertain_failures();
    puts("Checked WDT4/TMR9 provider policy: PASS (no hardware MMIO)");
    return 0;
}
