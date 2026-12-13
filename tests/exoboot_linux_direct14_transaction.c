#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../exoboot/remote/linux_direct14_transaction.h"

struct fixture {
    int fail_step;
    int fail_status;
    int poll_status;
    int unmount_status;
    unsigned calls[LINUX_DIRECT14_TX_STEP_COUNT];
    unsigned trace[LINUX_DIRECT14_TX_STEP_COUNT];
    unsigned trace_count;
};

static int invoke(void *opaque, enum linux_direct14_transaction_step step)
{
    struct fixture *f = opaque;
    assert(f->trace_count < LINUX_DIRECT14_TX_STEP_COUNT);
    f->trace[f->trace_count++] = (unsigned)step;
    ++f->calls[step];
    if (step == LINUX_DIRECT14_TX_SD_UNMOUNT && f->unmount_status != 1)
        return f->unmount_status;
    if ((int)step == f->fail_step)
        return f->fail_status;
    if (step == LINUX_DIRECT14_TX_STOP_POLL)
        return f->poll_status;
    return 1;
}

static struct fixture fresh(void)
{
    struct fixture f;
    memset(&f, 0, sizeof f);
    f.fail_step = -1;
    f.fail_status = 0;
    f.poll_status = 1;
    f.unmount_status = 1;
    return f;
}

int main(void)
{
    assert(linux_direct14_transaction_checked_unmount(0) == 1);
    assert(linux_direct14_transaction_checked_unmount(1) == -1);
    assert(linux_direct14_transaction_checked_quiesce(1) == 1);
    assert(linux_direct14_transaction_checked_quiesce(0) == -1);

    struct fixture f = fresh();
    struct linux_direct14_transaction_result r =
        linux_direct14_transaction_run(invoke, &f);
    assert(r.outcome == LINUX_DIRECT14_TX_COMPLETE);
    assert(r.cpu_started && r.cpu_stopped && r.snapshot_ready);
    assert(!r.quarantined && f.trace_count == LINUX_DIRECT14_TX_STEP_COUNT);
    for (unsigned i = 0; i < LINUX_DIRECT14_TX_STEP_COUNT; ++i)
        assert(f.trace[i] == i && f.calls[i] == 1);

    /* Every failure through cache clean is pre-power and must suppress both
     * CPU start and every post-start callback. This includes SD unmount. */
    for (int failed = LINUX_DIRECT14_TX_RAMDISK_RETIRE;
         failed < LINUX_DIRECT14_TX_CPU_START; ++failed) {
        f = fresh(); f.fail_step = failed;
        r = linux_direct14_transaction_run(invoke, &f);
        assert(r.outcome == LINUX_DIRECT14_TX_PREPOWER_FAILED);
        assert(r.failed_step == (uint32_t)failed);
        assert(!r.cpu_started && !r.cpu_stopped && !r.snapshot_ready);
        assert(!f.calls[LINUX_DIRECT14_TX_CPU_START]);
        assert(!f.calls[LINUX_DIRECT14_TX_CPU_STOP]);
        assert(!f.calls[LINUX_DIRECT14_TX_SNAPSHOT]);
        if (failed >= LINUX_DIRECT14_TX_SD_MOUNT &&
            failed <= LINUX_DIRECT14_TX_INITRAMFS_READ_HASH_CLOSE)
            assert(f.calls[LINUX_DIRECT14_TX_SD_UNMOUNT] == 1);
    }
    f = fresh(); f.fail_step = LINUX_DIRECT14_TX_SD_MOUNT;
    f.unmount_status = -1;
    r = linux_direct14_transaction_run(invoke, &f);
    assert(r.failed_step == LINUX_DIRECT14_TX_SD_UNMOUNT);
    assert(r.quarantined && !r.cpu_started);
    assert(f.calls[LINUX_DIRECT14_TX_SD_UNMOUNT] == 1);
    f = fresh(); f.fail_step = LINUX_DIRECT14_TX_KERNEL_READ_HASH_CLOSE;
    f.unmount_status = -1;
    r = linux_direct14_transaction_run(invoke, &f);
    assert(r.outcome == LINUX_DIRECT14_TX_PREPOWER_FAILED);
    assert(r.failed_step == LINUX_DIRECT14_TX_SD_UNMOUNT);
    assert(r.quarantined && !r.cpu_started);
    assert(f.calls[LINUX_DIRECT14_TX_SD_UNMOUNT] == 1);
    f = fresh(); f.fail_step = LINUX_DIRECT14_TX_CACHE_CLEAN;
    f.fail_status = -1;
    r = linux_direct14_transaction_run(invoke, &f);
    assert(r.quarantined && !r.cpu_started);

    f = fresh(); f.fail_step = LINUX_DIRECT14_TX_CPU_START;
    r = linux_direct14_transaction_run(invoke, &f);
    assert(r.outcome == LINUX_DIRECT14_TX_START_FAILED);
    assert(!r.cpu_started && !f.calls[LINUX_DIRECT14_TX_CPU_STOP]);

    /* A clean timeout, thermal cutoff, sensor refusal or content difference
     * from STOP_POLL still performs checked stop, final invalid and snapshot
     * in exactly that order. */
    f = fresh(); f.poll_status = 0;
    r = linux_direct14_transaction_run(invoke, &f);
    assert(r.outcome == LINUX_DIRECT14_TX_POLL_FAILED);
    assert(r.cpu_started && r.cpu_stopped && r.snapshot_ready);
    assert(f.calls[LINUX_DIRECT14_TX_CPU_STOP] == 1);
    assert(f.calls[LINUX_DIRECT14_TX_FINAL_INVALID] == 1);
    assert(f.calls[LINUX_DIRECT14_TX_SNAPSHOT] == 1);
    assert(f.trace[LINUX_DIRECT14_TX_STOP_POLL] ==
        LINUX_DIRECT14_TX_STOP_POLL);
    assert(f.trace[LINUX_DIRECT14_TX_CPU_STOP] ==
        LINUX_DIRECT14_TX_CPU_STOP);
    assert(f.trace[LINUX_DIRECT14_TX_FINAL_INVALID] ==
        LINUX_DIRECT14_TX_FINAL_INVALID);
    assert(f.trace[LINUX_DIRECT14_TX_SNAPSHOT] ==
        LINUX_DIRECT14_TX_SNAPSHOT);

    /* Addressed-cache uncertainty still forces checked stop and the mandatory
     * final whole-cache invalidation, then quarantines without a snapshot. */
    f = fresh(); f.poll_status = -1;
    r = linux_direct14_transaction_run(invoke, &f);
    assert(r.outcome == LINUX_DIRECT14_TX_POLL_UNCERTAIN);
    assert(r.cpu_started && r.cpu_stopped && r.quarantined);
    assert(f.calls[LINUX_DIRECT14_TX_CPU_STOP] == 1);
    assert(f.calls[LINUX_DIRECT14_TX_FINAL_INVALID] == 1);
    assert(!f.calls[LINUX_DIRECT14_TX_SNAPSHOT]);

    f = fresh(); f.poll_status = -1;
    f.fail_step = LINUX_DIRECT14_TX_FINAL_INVALID; f.fail_status = -1;
    r = linux_direct14_transaction_run(invoke, &f);
    assert(r.outcome == LINUX_DIRECT14_TX_FINAL_INVALID_FAILED);
    assert(r.failed_step == LINUX_DIRECT14_TX_FINAL_INVALID);
    assert(r.cpu_started && r.cpu_stopped && r.quarantined);
    assert(!f.calls[LINUX_DIRECT14_TX_SNAPSHOT]);

    f = fresh(); f.fail_step = LINUX_DIRECT14_TX_CPU_STOP;
    f.fail_status = -1;
    r = linux_direct14_transaction_run(invoke, &f);
    assert(r.outcome == LINUX_DIRECT14_TX_STOP_FAILED);
    assert(r.cpu_started && !r.cpu_stopped && r.quarantined);
    assert(!f.calls[LINUX_DIRECT14_TX_SNAPSHOT]);

    f = fresh(); f.fail_step = LINUX_DIRECT14_TX_FINAL_INVALID;
    f.fail_status = -1;
    r = linux_direct14_transaction_run(invoke, &f);
    assert(r.outcome == LINUX_DIRECT14_TX_FINAL_INVALID_FAILED);
    assert(r.cpu_started && r.cpu_stopped && r.quarantined);
    assert(!f.calls[LINUX_DIRECT14_TX_SNAPSHOT]);

    f = fresh(); f.fail_step = LINUX_DIRECT14_TX_SNAPSHOT;
    f.fail_status = -1;
    r = linux_direct14_transaction_run(invoke, &f);
    assert(r.outcome == LINUX_DIRECT14_TX_SNAPSHOT_FAILED);
    assert(r.cpu_started && r.cpu_stopped && !r.snapshot_ready);
    assert(r.failed_step == LINUX_DIRECT14_TX_SNAPSHOT && r.quarantined);

    f = fresh(); f.fail_step = LINUX_DIRECT14_TX_SNAPSHOT;
    r = linux_direct14_transaction_run(invoke, &f);
    assert(r.outcome == LINUX_DIRECT14_TX_SNAPSHOT_FAILED);
    assert(r.failed_step == LINUX_DIRECT14_TX_SNAPSHOT);
    assert(r.cpu_started && r.cpu_stopped && !r.snapshot_ready && !r.quarantined);

    puts("Linux direct profile14 lifecycle order/failure injection: PASS");
    return 0;
}
