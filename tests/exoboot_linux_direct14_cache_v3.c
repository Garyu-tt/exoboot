/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../exoboot/remote/linux_direct14_assets.h"
#include "../exoboot/remote/linux_direct14_diagnostic.h"
#include "../exoboot/remote/linux_direct14_lab.h"

static void make_progress(uint32_t *snapshot, uint32_t phase)
{
    memset(snapshot, 0,
        LINUX_DIRECT14_SNAPSHOT_WORDS * sizeof snapshot[0]);
    snapshot[LINUX_DIRECT14_PROGRESS_MAGIC_WORD] =
        LINUX_DIRECT14_PROGRESS_MAGIC;
    snapshot[LINUX_DIRECT14_PROGRESS_SEQUENCE] = 1;
    snapshot[LINUX_DIRECT14_PROGRESS_PHASE_STATUS] = phase;
    snapshot[LINUX_DIRECT14_PROGRESS_VALUE] = UINT32_C(0x80803519);
    snapshot[LINUX_DIRECT14_PROGRESS_HEARTBEAT] =
        (UINT32_C(0x44ff) << 16) | UINT32_C(0x1835);
    snapshot[LINUX_DIRECT14_PROGRESS_RIP_LO] = UINT32_C(0xb0208000);
    snapshot[LINUX_DIRECT14_PROGRESS_CRC32C] = linux_direct14_crc32c(
        snapshot + LINUX_DIRECT14_PROGRESS_WORD,
        LINUX_DIRECT14_PROGRESS_WORDS - 1);
}

int main(void)
{
    uint32_t snapshot[LINUX_DIRECT14_SNAPSHOT_WORDS];
    struct linux_direct14_progress progress;

#if defined(EXO_R228_PROFILE15_NATIVE)
    assert(LINUX_DIRECT14_LAB_VERSION == 4);
    assert(LINUX_DIRECT14_DIAGNOSTIC_VERSION == 4);
    assert(LINUX_DIRECT14_PROGRESS_PHASE_MAX == 19);
    const struct linux_direct14_asset *runtime =
        linux_direct14_asset_by_id(LINUX_DIRECT14_ASSET_RUNTIME);
    assert(runtime && runtime->size == 2097152);
#if defined(EXO_R228_PROFILE15_FIXED128)
    assert(!strcmp(runtime->path, "skrillex/linux-direct-elf4-native-fixed128.bin"));
    assert(!strcmp(runtime->part_path, "skrillex/linux-direct-elf4-native-fixed128.bin.part"));
    static const uint8_t expected_runtime_sha256[32] = {
    0x2d,0x12,0xfc,0xc9,0x52,0x37,0xfa,0x03,
    0x67,0xf0,0x76,0xb5,0x02,0xcf,0x58,0x6d,
    0x37,0xbd,0x3f,0x64,0xde,0x3a,0xbd,0x12,
    0x46,0x5e,0x0f,0x2f,0x98,0x02,0xa0,0x77
    };
#else
    assert(!strcmp(runtime->path, "skrillex/linux-direct-elf4-native-v4.bin"));
    assert(!strcmp(runtime->part_path, "skrillex/linux-direct-elf4-native-v4.bin.part"));
    static const uint8_t expected_runtime_sha256[32] = {
        0x53,0x71,0x73,0xa3,0x3d,0x6d,0x8e,0x34,
        0x9a,0x04,0x34,0x6a,0x08,0x59,0xa5,0x6e,
        0x43,0x50,0xd7,0xc0,0x04,0x36,0x2d,0xe8,
        0x04,0x3f,0xcd,0x6d,0xb8,0x76,0x49,0xc2
    };
#endif
    assert(!memcmp(runtime->sha256, expected_runtime_sha256, 32));
    assert(LINUX_DIRECT15_NATIVE_ARENA_ADDRESS == LINUX_DIRECT14_RUNTIME_END);
    assert(LINUX_DIRECT15_NATIVE_ARENA_BYTES == UINT32_C(0x800000));
    assert(LINUX_DIRECT15_NATIVE_ARENA_END <= LINUX_DIRECT14_KERNEL_ADDRESS);
    struct linux_direct14_asset_session session;
    linux_direct14_asset_session_init(&session);
    assert(linux_direct14_asset_session_begin(&session,
        LINUX_DIRECT14_ASSET_RUNTIME, 1, 1,
        LINUX_DIRECT14_ASSET_CANONICAL_MISMATCH) ==
        LINUX_DIRECT14_ASSET_RESULT_CANONICAL_MISMATCH);
    assert(linux_direct14_asset_session_safe_for_start(&session));
    linux_direct14_asset_session_init(&session);
    assert(linux_direct14_asset_session_begin(&session,
        LINUX_DIRECT14_ASSET_RUNTIME, 1, 1,
        LINUX_DIRECT14_ASSET_CANONICAL_MISSING) ==
        LINUX_DIRECT14_ASSET_RESULT_OK);
    assert(session.phase == LINUX_DIRECT14_ASSET_PHASE_WRITING);
    assert(!linux_direct14_asset_session_safe_for_start(&session));
    make_progress(snapshot, LINUX_DIRECT14_PROGRESS_MMU_BEGIN);
    assert(linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
    make_progress(snapshot, LINUX_DIRECT14_PROGRESS_MMU_FAILED);
    assert(linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
#elif defined(EXO_R228_PROFILE14_CACHE_MMU)
    static const char old_cache_v3_runtime_path[] =
        "skrillex/linux-direct-elf4-cache-v3.bin";
    static const char old_cache_v3_part_path[] =
        "skrillex/linux-direct-elf4-cache-v3.bin.part";
    assert(LINUX_DIRECT14_LAB_VERSION == 3);
    assert(LINUX_DIRECT14_DIAGNOSTIC_VERSION == 3);
    assert(LINUX_DIRECT14_PROGRESS_PHASE_MAX == 19);
    assert(!strcmp(LINUX_DIRECT14_RUNTIME_PATH,
        "skrillex/linux-direct-elf4-cache-v31.bin"));
    assert(!strcmp(LINUX_DIRECT14_RUNTIME_PART_PATH,
        "skrillex/linux-direct-elf4-cache-v31.bin.part"));
    assert(strcmp(LINUX_DIRECT14_RUNTIME_PATH,
        old_cache_v3_runtime_path));
    assert(strcmp(LINUX_DIRECT14_RUNTIME_PART_PATH,
        old_cache_v3_part_path));
    /* A mismatching file at the old versioned path cannot poison the new
     * canonical lookup: cache-v3.1 is MISSING and may begin atomically. */
    const struct linux_direct14_asset *runtime =
        linux_direct14_asset_by_id(LINUX_DIRECT14_ASSET_RUNTIME);
    assert(runtime && !strcmp(runtime->path, LINUX_DIRECT14_RUNTIME_PATH));
    struct linux_direct14_asset_session versioned_upgrade;
    linux_direct14_asset_session_init(&versioned_upgrade);
    assert(linux_direct14_asset_session_begin(&versioned_upgrade,
        LINUX_DIRECT14_ASSET_RUNTIME, 1, 1,
        LINUX_DIRECT14_ASSET_CANONICAL_MISSING) ==
        LINUX_DIRECT14_ASSET_RESULT_OK);
    assert(versioned_upgrade.phase == LINUX_DIRECT14_ASSET_PHASE_WRITING);

    /* Fail closed is unchanged for a mismatch at the v3.1 path itself. */
    struct linux_direct14_asset_session same_path_mismatch;
    linux_direct14_asset_session_init(&same_path_mismatch);
    assert(linux_direct14_asset_session_begin(&same_path_mismatch,
        LINUX_DIRECT14_ASSET_RUNTIME, 1, 1,
        LINUX_DIRECT14_ASSET_CANONICAL_MISMATCH) ==
        LINUX_DIRECT14_ASSET_RESULT_CANONICAL_MISMATCH);
    assert(linux_direct14_asset_session_safe_for_start(
        &same_path_mismatch));
    static const uint8_t expected_runtime_sha256[32] = {
        0xfc,0x39,0x6a,0x9f,0x7a,0xda,0xe0,0x1b,
        0x34,0x0d,0xcc,0x32,0xc7,0x65,0xae,0x4b,
        0xb3,0xac,0x59,0x95,0x32,0xfc,0x4b,0xd2,
        0xa5,0x07,0xca,0x36,0x12,0x26,0xa9,0x0e
    };
    assert(!memcmp(linux_direct14_runtime_sha256,
        expected_runtime_sha256, sizeof expected_runtime_sha256));

    make_progress(snapshot, LINUX_DIRECT14_PROGRESS_MMU_BEGIN);
    assert(linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
    make_progress(snapshot, LINUX_DIRECT14_PROGRESS_MMU_FAILED);
    assert(linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
#elif defined(EXO_R228_PROFILE14_DIAGNOSTIC)
    assert(LINUX_DIRECT14_LAB_VERSION == 2);
    assert(LINUX_DIRECT14_DIAGNOSTIC_VERSION == 2);
    assert(LINUX_DIRECT14_PROGRESS_PHASE_MAX == 16);
    assert(!strcmp(LINUX_DIRECT14_RUNTIME_PATH,
        "skrillex/linux-direct-elf4-progress-v2.bin"));
    assert(!strcmp(LINUX_DIRECT14_RUNTIME_PART_PATH,
        "skrillex/linux-direct-elf4-progress-v2.bin.part"));
    make_progress(snapshot, LINUX_DIRECT14_PROGRESS_MMU_BEGIN);
    assert(!linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
#else
#error "compile this contract with a diagnostic or cache/MMU selector"
#endif

    make_progress(snapshot, 20);
    assert(!linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
    make_progress(snapshot, 1);
    snapshot[LINUX_DIRECT14_PROGRESS_PHASE_STATUS] |= UINT32_C(0x00010000);
    snapshot[LINUX_DIRECT14_PROGRESS_CRC32C] = linux_direct14_crc32c(
        snapshot + LINUX_DIRECT14_PROGRESS_WORD,
        LINUX_DIRECT14_PROGRESS_WORDS - 1);
    assert(!linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));

    puts("Linux direct profile14 cache/MMU isolation: PASS");
    return 0;
}
