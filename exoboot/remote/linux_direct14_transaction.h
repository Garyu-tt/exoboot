/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT14_TRANSACTION_H
#define EXOBOOT_LINUX_DIRECT14_TRANSACTION_H

#include <stdint.h>

/* Pure fail-closed ordering core shared by the hardware caller and exhaustive
 * host failure injection. A callback returns 1 for a completed step, 0 for a
 * clean refusal/result, and -1 when hardware cleanup is uncertain. */
enum linux_direct14_transaction_step {
    LINUX_DIRECT14_TX_RAMDISK_RETIRE = 0,
    LINUX_DIRECT14_TX_SD_MOUNT,
    LINUX_DIRECT14_TX_RUNTIME_READ_HASH_CLOSE,
    LINUX_DIRECT14_TX_KERNEL_READ_HASH_CLOSE,
    LINUX_DIRECT14_TX_INITRAMFS_READ_HASH_CLOSE,
    LINUX_DIRECT14_TX_SD_UNMOUNT,
    LINUX_DIRECT14_TX_STORAGE_QUIESCE,
    LINUX_DIRECT14_TX_GUEST_ZERO,
    LINUX_DIRECT14_TX_INPUT_PREPARE,
    LINUX_DIRECT14_TX_CACHE_CLEAN,
    LINUX_DIRECT14_TX_CPU_START,
    LINUX_DIRECT14_TX_STOP_POLL,
    LINUX_DIRECT14_TX_CPU_STOP,
    LINUX_DIRECT14_TX_FINAL_INVALID,
    LINUX_DIRECT14_TX_SNAPSHOT,
    LINUX_DIRECT14_TX_STEP_COUNT
};

enum linux_direct14_transaction_outcome {
    LINUX_DIRECT14_TX_COMPLETE = 0,
    LINUX_DIRECT14_TX_PREPOWER_FAILED,
    LINUX_DIRECT14_TX_START_FAILED,
    LINUX_DIRECT14_TX_POLL_FAILED,
    LINUX_DIRECT14_TX_POLL_UNCERTAIN,
    LINUX_DIRECT14_TX_STOP_FAILED,
    LINUX_DIRECT14_TX_FINAL_INVALID_FAILED,
    LINUX_DIRECT14_TX_SNAPSHOT_FAILED
};

struct linux_direct14_transaction_result {
    uint32_t outcome;
    uint32_t failed_step;
    uint32_t cpu_started;
    uint32_t cpu_stopped;
    uint32_t snapshot_ready;
    uint32_t quarantined;
};

typedef int (*linux_direct14_transaction_call)(void *context,
    enum linux_direct14_transaction_step step);

/* sd_unmount_checked() uses zero for a confirmed retirement.  Preserve its
 * nonzero result as uncertainty: reconnecting USB after a partially retired
 * FAT/controller stack is not a clean refusal.  The target callback and host
 * failure-injection test deliberately share this exact mapping. */
static inline int linux_direct14_transaction_checked_unmount(int failed)
{
    return failed ? -1 : 1;
}

/* This check runs after RAM-disk retirement and an SD mount/read/unmount
 * cycle. Any aggregate storage-retirement failure is therefore uncertain. */
static inline int linux_direct14_transaction_checked_quiesce(int complete)
{
    return complete ? 1 : -1;
}

/* Shared tail for a caller already holding inputs, memory and DMA
 * exclusion. STOP never substitutes for checked CPU retirement. */
static inline struct linux_direct14_transaction_result
linux_direct14_transaction_cpu(linux_direct14_transaction_call call,void *context)
{
    struct linux_direct14_transaction_result result = {
        .outcome = LINUX_DIRECT14_TX_PREPOWER_FAILED,
        .failed_step = UINT32_MAX
    };
    if (!call) return result;
    int status = call(context, LINUX_DIRECT14_TX_CPU_START);
    if (status != 1) {
        result.outcome = LINUX_DIRECT14_TX_START_FAILED;
        result.failed_step = LINUX_DIRECT14_TX_CPU_START;
        result.quarantined = status < 0;
        return result;
    }
    result.cpu_started = 1;

    int poll = call(context, LINUX_DIRECT14_TX_STOP_POLL);
    status = call(context, LINUX_DIRECT14_TX_CPU_STOP);
    if (status != 1) {
        result.outcome = LINUX_DIRECT14_TX_STOP_FAILED;
        result.failed_step = LINUX_DIRECT14_TX_CPU_STOP;
        result.quarantined = 1;
        return result;
    }
    result.cpu_stopped = 1;

    status = call(context, LINUX_DIRECT14_TX_FINAL_INVALID);
    if (status != 1) {
        result.outcome = LINUX_DIRECT14_TX_FINAL_INVALID_FAILED;
        result.failed_step = LINUX_DIRECT14_TX_FINAL_INVALID;
        result.quarantined = 1;
        return result;
    }
    if (poll < 0) {
        result.outcome = LINUX_DIRECT14_TX_POLL_UNCERTAIN;
        result.failed_step = LINUX_DIRECT14_TX_STOP_POLL;
        result.quarantined = 1;
        return result;
    }
    status = call(context, LINUX_DIRECT14_TX_SNAPSHOT);
    if (status != 1) {
        result.outcome = LINUX_DIRECT14_TX_SNAPSHOT_FAILED;
        result.failed_step = LINUX_DIRECT14_TX_SNAPSHOT;
        return result;
    }
    result.snapshot_ready = 1;
    if (poll == 1) {
        result.outcome = LINUX_DIRECT14_TX_COMPLETE;
    } else {
        result.outcome = LINUX_DIRECT14_TX_POLL_FAILED;
        result.failed_step = LINUX_DIRECT14_TX_STOP_POLL;
    }
    return result;
}

static inline struct linux_direct14_transaction_result
linux_direct14_transaction_run(linux_direct14_transaction_call call,
    void *context)
{
    struct linux_direct14_transaction_result result = {
        .outcome = LINUX_DIRECT14_TX_PREPOWER_FAILED,
        .failed_step = UINT32_MAX
    };
    if (!call)
        return result;

    for (unsigned step = LINUX_DIRECT14_TX_RAMDISK_RETIRE;
         step < LINUX_DIRECT14_TX_CPU_START; ++step) {
        int status = call(context,
            (enum linux_direct14_transaction_step)step);
        if (status != 1) {
            result.failed_step = step;
            result.quarantined = status < 0;
            /* Once mount succeeded, every asset read/hash failure must retire
             * SD before USB can reconnect. A failed retirement supersedes
             * the clean asset failure because controller state is unknown. */
            if (step >= LINUX_DIRECT14_TX_SD_MOUNT &&
                step < LINUX_DIRECT14_TX_SD_UNMOUNT) {
                int cleanup = call(context, LINUX_DIRECT14_TX_SD_UNMOUNT);
                if (cleanup != 1) {
                    result.failed_step = LINUX_DIRECT14_TX_SD_UNMOUNT;
                    result.quarantined = 1;
                }
            }
            return result;
        }
    }

    return linux_direct14_transaction_cpu(call, context);
}

#endif
