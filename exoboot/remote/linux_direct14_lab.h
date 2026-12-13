/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT14_LAB_H
#define EXOBOOT_LINUX_DIRECT14_LAB_H

#include <stddef.h>
#include <stdint.h>

/*
 * Compile-gated physical launcher contract for linux_direct14.h.  These are
 * management/lifecycle values, not part of the opaque runtime's mailbox ABI.
 * A start request deliberately carries no path, address, size or free-form
 * timeout: all of those remain fixed by the reviewed firmware image.
 */
enum {
#if defined(EXO_R228_PROFILE15_NATIVE)
    LINUX_DIRECT14_LAB_VERSION = 4,
#elif defined(EXO_R228_PROFILE14_CACHE_MMU)
    LINUX_DIRECT14_LAB_VERSION = 3,
#elif defined(EXO_R228_PROFILE14_DIAGNOSTIC)
    LINUX_DIRECT14_LAB_VERSION = 2,
#else
    LINUX_DIRECT14_LAB_VERSION = 1,
#endif
    /* Exact qemu-aarch64 parity is 10.26 s for 542408 retired instructions.
     * Ten minutes is a 58x bounded hardware margin without a long USB loss. */
    LINUX_DIRECT14_LAB_TIMEOUT_MS = 600000,
    LINUX_DIRECT14_LAB_POLL_MS = 100,
    LINUX_DIRECT14_LAB_CACHE_BUDGET_US = 10000,
    LINUX_DIRECT14_LAB_CACHE_MAX_READS = 100000,
    LINUX_DIRECT14_LAB_READ_WORDS = 120,
    LINUX_DIRECT14_LAB_STATUS_BYTES = 300,
    LINUX_DIRECT14_LAB_STATUS_HEADER_WORDS = 16,
    LINUX_DIRECT14_LAB_LINE_RECEIPT_WORDS = 15
};

enum linux_direct14_lab_state {
    LINUX_DIRECT14_LAB_DISABLED = 0,
    LINUX_DIRECT14_LAB_IDLE = 1,
    LINUX_DIRECT14_LAB_RUNNING = 2,
    LINUX_DIRECT14_LAB_COMPLETE = 3,
    LINUX_DIRECT14_LAB_FAILED = 4
};

enum linux_direct14_lab_verdict {
    LINUX_DIRECT14_LAB_NO_VERDICT = 0,
    LINUX_DIRECT14_LAB_PASS = 1,
    LINUX_DIRECT14_LAB_DIFFERENT = 2,
    LINUX_DIRECT14_LAB_ERROR = 3
};

enum linux_direct14_lab_error {
    LINUX_DIRECT14_LAB_ERROR_NONE = 0,
    LINUX_DIRECT14_LAB_ERROR_NOT_TRIAL,
    LINUX_DIRECT14_LAB_ERROR_USB_BUSY,
    LINUX_DIRECT14_LAB_ERROR_SD_MOUNT,
    LINUX_DIRECT14_LAB_ERROR_RUNTIME_READ,
    LINUX_DIRECT14_LAB_ERROR_RUNTIME_HASH,
    LINUX_DIRECT14_LAB_ERROR_KERNEL_READ,
    LINUX_DIRECT14_LAB_ERROR_KERNEL_HASH,
    LINUX_DIRECT14_LAB_ERROR_INITRAMFS_READ,
    LINUX_DIRECT14_LAB_ERROR_INITRAMFS_HASH,
    LINUX_DIRECT14_LAB_ERROR_ADDRESS,
    LINUX_DIRECT14_LAB_ERROR_SNAPSHOT_HASH,
    LINUX_DIRECT14_LAB_ERROR_POWER_START,
    LINUX_DIRECT14_LAB_ERROR_POWER_STOP,
    LINUX_DIRECT14_LAB_ERROR_PRECONDITION,
    LINUX_DIRECT14_LAB_ERROR_CACHE_CLEAN,
    LINUX_DIRECT14_LAB_ERROR_CACHE_INVALID,
    LINUX_DIRECT14_LAB_ERROR_RAM_DISK_BUSY,
    LINUX_DIRECT14_LAB_ERROR_SD_UNMOUNT,
    LINUX_DIRECT14_LAB_ERROR_STORAGE_QUIESCE,
    LINUX_DIRECT14_LAB_ERROR_STOP_INVALIDATE,
    LINUX_DIRECT14_LAB_ERROR_TIMEOUT,
    LINUX_DIRECT14_LAB_ERROR_INPUT_PREPARE,
    LINUX_DIRECT14_LAB_ERROR_STOP_VALUE,
    LINUX_DIRECT14_LAB_ERROR_CHAINLOADER_BUSY
};

enum linux_direct14_lab_flag {
    LINUX_DIRECT14_LAB_FLAG_QUARANTINED = 1u << 0,
    LINUX_DIRECT14_LAB_FLAG_CPU_STARTED = 1u << 1,
    LINUX_DIRECT14_LAB_FLAG_CPU_STOPPED = 1u << 2,
    LINUX_DIRECT14_LAB_FLAG_FINAL_INVALID = 1u << 3,
    LINUX_DIRECT14_LAB_FLAG_ASSETS_VERIFIED = 1u << 4,
    LINUX_DIRECT14_LAB_FLAG_INPUTS_PUBLISHED = 1u << 5,
    LINUX_DIRECT14_LAB_FLAG_STORAGE_QUIESCED = 1u << 6,
    LINUX_DIRECT14_LAB_FLAG_STOP_OBSERVED = 1u << 7
};

static inline int linux_direct14_lab_start_request_allowed(size_t bytes,
    uint32_t version, uint32_t timeout_ms)
{
    return bytes == 12 && version == LINUX_DIRECT14_LAB_VERSION &&
        timeout_ms == LINUX_DIRECT14_LAB_TIMEOUT_MS;
}

/* Physical qualification is intentionally one-directional: unconfirmed A
 * may run only while verified B remains the confirmed rollback slot. */
static inline int linux_direct14_lab_trial_allowed(uint32_t good,
    uint32_t trial, uint32_t runtime_marker)
{
    return good == 1 && trial == 0 && runtime_marker == UINT32_C(0xa0);
}

static inline int linux_direct14_lab_ownership_allowed(int usb_owner_none,
    int usb_idle, int usb_dma_quiesced, int chainloader_inactive)
{
    return usb_owner_none && usb_idle && usb_dma_quiesced &&
        chainloader_inactive;
}

_Static_assert(LINUX_DIRECT14_LAB_STATUS_BYTES <= 500,
    "profile14 status exceeds one MEAPI reply");
_Static_assert(LINUX_DIRECT14_LAB_POLL_MS > 0,
    "profile14 STOP poll must be bounded");
_Static_assert(LINUX_DIRECT14_LAB_TIMEOUT_MS < UINT32_C(0x80000000),
    "profile14 timeout must remain wrap-safe");
_Static_assert(LINUX_DIRECT14_LAB_TIMEOUT_MS / LINUX_DIRECT14_LAB_POLL_MS <
    UINT32_MAX, "profile14 STOP poll counter overflows");

#endif
