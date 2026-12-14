/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT14_ASSETS_H
#define EXOBOOT_LINUX_DIRECT14_ASSETS_H

#include <stddef.h>
#include <stdint.h>

#include "linux_direct14.h"

/* Paths, addresses and digests never cross the authenticated wire. */
enum {
    LINUX_DIRECT14_ASSET_PROTOCOL_VERSION = 1,
    LINUX_DIRECT14_ASSET_RUNTIME = 1,
    LINUX_DIRECT14_ASSET_KERNEL = 2,
    LINUX_DIRECT14_ASSET_INITRAMFS = 3,
    LINUX_DIRECT14_ASSET_MAX_CHUNK = 472,
    LINUX_DIRECT14_ASSET_STATUS_BYTES = 96
};

#if defined(EXO_R228_PROFILE15_TIMED)
#define LINUX_DIRECT14_RUNTIME_PART_PATH "skrillex/linux-direct-elf4-native-timed.bin.part"
#elif defined(EXO_R228_PROFILE15_LIVE)
#define LINUX_DIRECT14_RUNTIME_PART_PATH "skrillex/linux-direct-elf4-native-live.bin.part"
#elif defined(EXO_R228_PROFILE15_PROFILE)
#define LINUX_DIRECT14_RUNTIME_PART_PATH "skrillex/linux-direct-elf4-native-profile.bin.part"
#elif defined(EXO_R228_PROFILE15_FIXED128)
#define LINUX_DIRECT14_RUNTIME_PART_PATH "skrillex/linux-direct-elf4-native-fixed128.bin.part"
#elif defined(EXO_R228_PROFILE15_NATIVE)
#define LINUX_DIRECT14_RUNTIME_PART_PATH \
    "skrillex/linux-direct-elf4-native-v4.bin.part"
#elif defined(EXO_R228_PROFILE14_CACHE_MMU)
#define LINUX_DIRECT14_RUNTIME_PART_PATH \
    "skrillex/linux-direct-elf4-cache-v31.bin.part"
#elif defined(EXO_R228_PROFILE14_DIAGNOSTIC)
#define LINUX_DIRECT14_RUNTIME_PART_PATH \
    "skrillex/linux-direct-elf4-progress-v2.bin.part"
#else
#define LINUX_DIRECT14_RUNTIME_PART_PATH \
    "skrillex/linux-direct-elf4.bin.part"
#endif
#define LINUX_DIRECT14_KERNEL_PART_PATH \
    "skrillex/linux-direct-kernel.bin.part"
#define LINUX_DIRECT14_INITRAMFS_PART_PATH \
    "skrillex/linux-direct-initramfs.cpio.part"

struct linux_direct14_asset {
    uint32_t id;
    const char *path;
    const char *part_path;
    uint32_t size;
    const uint8_t *sha256;
};

static const struct linux_direct14_asset linux_direct14_assets[] = {
    { LINUX_DIRECT14_ASSET_RUNTIME, LINUX_DIRECT14_RUNTIME_PATH,
      LINUX_DIRECT14_RUNTIME_PART_PATH, LINUX_DIRECT14_RUNTIME_BYTES,
      linux_direct14_runtime_sha256 },
    { LINUX_DIRECT14_ASSET_KERNEL, LINUX_DIRECT14_KERNEL_PATH,
      LINUX_DIRECT14_KERNEL_PART_PATH, LINUX_DIRECT14_KERNEL_BYTES,
      linux_direct14_kernel_sha256 },
    { LINUX_DIRECT14_ASSET_INITRAMFS, LINUX_DIRECT14_INITRAMFS_PATH,
      LINUX_DIRECT14_INITRAMFS_PART_PATH, LINUX_DIRECT14_INITRAMFS_BYTES,
      linux_direct14_initramfs_sha256 }
};

static inline const struct linux_direct14_asset *
linux_direct14_asset_by_id(uint32_t id)
{
    for (size_t i = 0;
         i < sizeof linux_direct14_assets / sizeof linux_direct14_assets[0];
         ++i)
        if (linux_direct14_assets[i].id == id)
            return &linux_direct14_assets[i];
    return NULL;
}

enum linux_direct14_asset_canonical_state {
    LINUX_DIRECT14_ASSET_CANONICAL_UNKNOWN = 0,
    LINUX_DIRECT14_ASSET_CANONICAL_MISSING = 1,
    LINUX_DIRECT14_ASSET_CANONICAL_READY = 2,
    LINUX_DIRECT14_ASSET_CANONICAL_MISMATCH = 3,
    LINUX_DIRECT14_ASSET_CANONICAL_IO_ERROR = 4
};

/* Rename is not READY: the canonical file must be read back once more. */
enum linux_direct14_asset_phase {
    LINUX_DIRECT14_ASSET_PHASE_IDLE = 0,
    LINUX_DIRECT14_ASSET_PHASE_WRITING = 1,
    LINUX_DIRECT14_ASSET_PHASE_SYNCED = 2,
    LINUX_DIRECT14_ASSET_PHASE_CLOSED = 3,
    LINUX_DIRECT14_ASSET_PHASE_VERIFIED = 4,
    LINUX_DIRECT14_ASSET_PHASE_RENAMED = 5,
    LINUX_DIRECT14_ASSET_PHASE_REVERIFIED = 6,
    LINUX_DIRECT14_ASSET_PHASE_UNCERTAIN = 7
};

enum linux_direct14_asset_result {
    LINUX_DIRECT14_ASSET_RESULT_OK = 0,
    LINUX_DIRECT14_ASSET_RESULT_BAD_ARGUMENT,
    LINUX_DIRECT14_ASSET_RESULT_NOT_TRIAL,
    LINUX_DIRECT14_ASSET_RESULT_JOB_BUSY,
    LINUX_DIRECT14_ASSET_RESULT_SESSION_BUSY,
    LINUX_DIRECT14_ASSET_RESULT_CANONICAL_READY,
    LINUX_DIRECT14_ASSET_RESULT_CANONICAL_MISMATCH,
    LINUX_DIRECT14_ASSET_RESULT_WRONG_PHASE,
    LINUX_DIRECT14_ASSET_RESULT_WRONG_OFFSET,
    LINUX_DIRECT14_ASSET_RESULT_WRONG_SIZE,
    LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO,
    LINUX_DIRECT14_ASSET_RESULT_HASH_MISMATCH,
    LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN
};

static inline int linux_direct14_asset_trial_allowed(uint32_t good,
    uint32_t trial, uint32_t runtime_marker)
{
    /* Slot B remains confirmed while unconfirmed slot A is running. */
    return good == 1 && trial == 0 && runtime_marker == UINT32_C(0xa0);
}

struct linux_direct14_asset_session {
    uint32_t phase;
    uint32_t asset_id;
    uint32_t received;
    uint32_t expected;
};

static inline void linux_direct14_asset_session_init(
    struct linux_direct14_asset_session *session)
{
    if (!session)
        return;
    session->phase = LINUX_DIRECT14_ASSET_PHASE_IDLE;
    session->asset_id = 0;
    session->received = 0;
    session->expected = 0;
}

static inline int linux_direct14_asset_session_safe_for_start(
    const struct linux_direct14_asset_session *session)
{
    return session && session->phase == LINUX_DIRECT14_ASSET_PHASE_IDLE &&
        !session->asset_id && !session->received && !session->expected;
}

static inline int linux_direct14_asset_session_needs_cleanup(
    const struct linux_direct14_asset_session *session, int file_open,
    int mount_owned)
{
    return file_open || mount_owned ||
        !linux_direct14_asset_session_safe_for_start(session);
}

static inline enum linux_direct14_asset_result
linux_direct14_asset_session_begin(
    struct linux_direct14_asset_session *session, uint32_t asset_id,
    int trial_allowed, int job_idle,
    enum linux_direct14_asset_canonical_state canonical)
{
    const struct linux_direct14_asset *asset =
        linux_direct14_asset_by_id(asset_id);
    if (!session || !asset)
        return LINUX_DIRECT14_ASSET_RESULT_BAD_ARGUMENT;
    if (session->phase == LINUX_DIRECT14_ASSET_PHASE_UNCERTAIN)
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    if (!linux_direct14_asset_session_safe_for_start(session))
        return LINUX_DIRECT14_ASSET_RESULT_SESSION_BUSY;
    if (!trial_allowed)
        return LINUX_DIRECT14_ASSET_RESULT_NOT_TRIAL;
    if (!job_idle)
        return LINUX_DIRECT14_ASSET_RESULT_JOB_BUSY;
    if (canonical == LINUX_DIRECT14_ASSET_CANONICAL_READY)
        return LINUX_DIRECT14_ASSET_RESULT_CANONICAL_READY;
    if (canonical == LINUX_DIRECT14_ASSET_CANONICAL_MISMATCH)
        return LINUX_DIRECT14_ASSET_RESULT_CANONICAL_MISMATCH;
    if (canonical != LINUX_DIRECT14_ASSET_CANONICAL_MISSING)
        return LINUX_DIRECT14_ASSET_RESULT_BAD_ARGUMENT;
    session->phase = LINUX_DIRECT14_ASSET_PHASE_WRITING;
    session->asset_id = asset_id;
    session->expected = asset->size;
    return LINUX_DIRECT14_ASSET_RESULT_OK;
}

static inline enum linux_direct14_asset_result
linux_direct14_asset_chunk_allowed(
    const struct linux_direct14_asset_session *session, uint32_t asset_id,
    uint32_t offset, size_t bytes)
{
    if (!session || !linux_direct14_asset_by_id(asset_id) || !bytes ||
        bytes > LINUX_DIRECT14_ASSET_MAX_CHUNK)
        return LINUX_DIRECT14_ASSET_RESULT_BAD_ARGUMENT;
    if (session->phase == LINUX_DIRECT14_ASSET_PHASE_UNCERTAIN)
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    if (session->phase != LINUX_DIRECT14_ASSET_PHASE_WRITING ||
        session->asset_id != asset_id)
        return LINUX_DIRECT14_ASSET_RESULT_WRONG_PHASE;
    if (offset != session->received)
        return LINUX_DIRECT14_ASSET_RESULT_WRONG_OFFSET;
    if (session->received > session->expected ||
        bytes > session->expected - session->received)
        return LINUX_DIRECT14_ASSET_RESULT_WRONG_SIZE;
    return LINUX_DIRECT14_ASSET_RESULT_OK;
}

static inline enum linux_direct14_asset_result
linux_direct14_asset_chunk_commit(
    struct linux_direct14_asset_session *session, uint32_t asset_id,
    uint32_t offset, size_t bytes)
{
    enum linux_direct14_asset_result result =
        linux_direct14_asset_chunk_allowed(session, asset_id, offset, bytes);
    if (result == LINUX_DIRECT14_ASSET_RESULT_OK)
        session->received += (uint32_t)bytes;
    return result;
}

static inline enum linux_direct14_asset_result
linux_direct14_asset_advance(struct linux_direct14_asset_session *session,
    uint32_t from, uint32_t to)
{
    if (!session)
        return LINUX_DIRECT14_ASSET_RESULT_BAD_ARGUMENT;
    if (session->phase == LINUX_DIRECT14_ASSET_PHASE_UNCERTAIN)
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    if (session->phase != from)
        return LINUX_DIRECT14_ASSET_RESULT_WRONG_PHASE;
    if (!((from == LINUX_DIRECT14_ASSET_PHASE_WRITING &&
           to == LINUX_DIRECT14_ASSET_PHASE_SYNCED) ||
          (from == LINUX_DIRECT14_ASSET_PHASE_SYNCED &&
           to == LINUX_DIRECT14_ASSET_PHASE_CLOSED) ||
          (from == LINUX_DIRECT14_ASSET_PHASE_CLOSED &&
           to == LINUX_DIRECT14_ASSET_PHASE_VERIFIED) ||
          (from == LINUX_DIRECT14_ASSET_PHASE_VERIFIED &&
           to == LINUX_DIRECT14_ASSET_PHASE_RENAMED) ||
          (from == LINUX_DIRECT14_ASSET_PHASE_RENAMED &&
           to == LINUX_DIRECT14_ASSET_PHASE_REVERIFIED)))
        return LINUX_DIRECT14_ASSET_RESULT_WRONG_PHASE;
    if (from == LINUX_DIRECT14_ASSET_PHASE_WRITING &&
        session->received != session->expected)
        return LINUX_DIRECT14_ASSET_RESULT_WRONG_SIZE;
    session->phase = to;
    return LINUX_DIRECT14_ASSET_RESULT_OK;
}

static inline void linux_direct14_asset_session_uncertain(
    struct linux_direct14_asset_session *session)
{
    if (session)
        session->phase = LINUX_DIRECT14_ASSET_PHASE_UNCERTAIN;
}

/* Call only after the handle is closed and this caller's mount is gone. */
static inline enum linux_direct14_asset_result
linux_direct14_asset_session_cancel_clean(
    struct linux_direct14_asset_session *session)
{
    if (!session)
        return LINUX_DIRECT14_ASSET_RESULT_BAD_ARGUMENT;
    if (session->phase == LINUX_DIRECT14_ASSET_PHASE_UNCERTAIN)
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    if (session->phase == LINUX_DIRECT14_ASSET_PHASE_RENAMED ||
        session->phase == LINUX_DIRECT14_ASSET_PHASE_REVERIFIED)
        return LINUX_DIRECT14_ASSET_RESULT_WRONG_PHASE;
    linux_direct14_asset_session_init(session);
    return LINUX_DIRECT14_ASSET_RESULT_OK;
}

static inline enum linux_direct14_asset_result
linux_direct14_asset_session_publish(
    struct linux_direct14_asset_session *session)
{
    if (!session)
        return LINUX_DIRECT14_ASSET_RESULT_BAD_ARGUMENT;
    if (session->phase != LINUX_DIRECT14_ASSET_PHASE_REVERIFIED)
        return session->phase == LINUX_DIRECT14_ASSET_PHASE_UNCERTAIN ?
            LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN :
            LINUX_DIRECT14_ASSET_RESULT_WRONG_PHASE;
    linux_direct14_asset_session_init(session);
    return LINUX_DIRECT14_ASSET_RESULT_OK;
}

static inline uint32_t linux_direct14_asset_wire_session_state(
    const struct linux_direct14_asset_session *session)
{
    if (!session || session->phase == LINUX_DIRECT14_ASSET_PHASE_UNCERTAIN)
        return 2;
    return session->phase == LINUX_DIRECT14_ASSET_PHASE_IDLE ? 0 : 1;
}

#endif
