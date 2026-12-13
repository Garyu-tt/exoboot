/* SPDX-License-Identifier: GPL-2.0-only */
#include <bdk.h>
#include <libs/fatfs/ff.h>
#include <sec/se.h>
#include <storage/ramdisk.h>
#include <storage/sd.h>
#include <usb/usbd.h>

#include "meapi_linux_direct14_assets.h"
#include "../../exoboot/core/sha256_stream.h"
#include "../../exoboot/remote/linux_direct14_assets.h"
#include "../../exoboot/remote/meapi_admin.h"
#include "../../exoboot/remote/usb_command.h"

#ifdef EXO_R228_PROFILE14_LAB

enum {
    LD14_ASSET_RECEIPT_IDLE = 0,
    LD14_ASSET_RECEIPT_WRITING = 1,
    LD14_ASSET_RECEIPT_READY = 2,
    LD14_ASSET_READY_MASK = 7
};

static struct linux_direct14_asset_session asset_session;
static FIL asset_file;
static bool asset_file_open, asset_mount_owned;
static bool (*asset_can_stage)(void);
static u32 asset_ready_mask;

_Static_assert(EXO_SHA256_STREAM_MAX_CHUNK == SE_LL_MAX_SIZE,
    "profile14 SHA stream limit diverged from Tegra210 SE");
_Static_assert(LINUX_DIRECT14_ASSET_MAX_CHUNK == MA_MAX_BODY - 8,
    "profile14 asset chunk no longer fills one authenticated body");

static int _asset_sha_oneshot(void *context, void *hash, const void *source,
    uint32_t size)
{
    (void)context;
    return se_sha_hash_256_oneshot(hash, source, (u32)size);
}

static int _asset_sha_start(void *context, void *hash, const void *source,
    uint32_t size)
{
    (void)context;
    return se_sha_hash_256_partial_start(hash, source, (u32)size, true);
}

static int _asset_sha_update(void *context, void *hash, const void *source,
    uint32_t size)
{
    (void)context;
    return se_sha_hash_256_partial_update(hash, source, (u32)size, true);
}

static int _asset_sha_end(void *context, void *hash, uint64_t total_size,
    const void *source, uint32_t size)
{
    (void)context;
    return se_sha_hash_256_partial_end(hash, (u64)total_size, source,
        (u32)size, true);
}

static const struct exo_sha256_stream_ops asset_sha_ops = {
    _asset_sha_oneshot, _asset_sha_start, _asset_sha_update,
    _asset_sha_end, NULL
};

static bool _asset_gate_open(void)
{
    return asset_can_stage && asset_can_stage() &&
        !usb_device_gadget_ums_is_active();
}

static void *_asset_scratch(const struct linux_direct14_asset *asset)
{
    if (asset->id == LINUX_DIRECT14_ASSET_RUNTIME)
        return (void *)(uintptr_t)LINUX_DIRECT14_RUNTIME_ADDRESS;
    if (asset->id == LINUX_DIRECT14_ASSET_KERNEL)
        return (void *)(uintptr_t)LINUX_DIRECT14_KERNEL_ADDRESS;
    if (asset->id == LINUX_DIRECT14_ASSET_INITRAMFS)
        return (void *)(uintptr_t)LINUX_DIRECT14_INITRAMFS_ADDRESS;
    return NULL;
}

static bool _asset_mount(void)
{
    if (!_asset_gate_open() || asset_mount_owned || asset_file_open ||
        sd_get_card_mounted())
        return false;
    /* Every fixed scratch address is inside the RAM-disk window. */
    if (ram_disk_deinit() || ram_disk_is_active() || sd_mount())
        return false;
    asset_mount_owned = true;
    return true;
}

static bool _asset_unmount(void)
{
    if (!asset_mount_owned)
        return !sd_get_card_mounted();
    if (asset_file_open || sd_unmount_checked() || sd_get_card_mounted())
        return false;
    asset_mount_owned = false;
    return true;
}

static bool _asset_close(void)
{
    if (!asset_file_open)
        return true;
    FRESULT result = f_close(&asset_file);
    asset_file_open = false;
    return result == FR_OK;
}

static bool _asset_cleanup_clean(void)
{
    bool clean = _asset_close();
    if (!_asset_unmount())
        clean = false;
    if (!clean) {
        linux_direct14_asset_session_uncertain(&asset_session);
        return false;
    }
    return linux_direct14_asset_session_cancel_clean(&asset_session) ==
        LINUX_DIRECT14_ASSET_RESULT_OK;
}

static enum linux_direct14_asset_canonical_state
_asset_scan(const struct linux_direct14_asset *asset, const char *path,
    u8 actual[32], bool update_ready_mask)
{
    FIL file;
    UINT got = 0;
    memset(actual, 0, 32);
    FRESULT result = f_open(&file, path, FA_READ | FA_OPEN_EXISTING);
    if (result == FR_NO_FILE) {
        if (update_ready_mask)
            asset_ready_mask &= ~(1u << (asset->id - 1));
        return LINUX_DIRECT14_ASSET_CANONICAL_MISSING;
    }
    if (result != FR_OK)
        goto io_error;
    if (f_size(&file) != asset->size) {
        result = f_close(&file);
        if (update_ready_mask)
            asset_ready_mask &= ~(1u << (asset->id - 1));
        return result == FR_OK ? LINUX_DIRECT14_ASSET_CANONICAL_MISMATCH :
            LINUX_DIRECT14_ASSET_CANONICAL_IO_ERROR;
    }
    void *scratch = _asset_scratch(asset);
    if (!scratch) {
        (void)f_close(&file);
        goto io_error;
    }
    result = f_read(&file, scratch, asset->size, &got);
    FRESULT close_result = f_close(&file);
    if (result != FR_OK || close_result != FR_OK || got != asset->size ||
        exo_sha256_stream_memory(actual, scratch, asset->size,
            &asset_sha_ops))
        goto io_error;
    if (!memcmp(actual, asset->sha256, 32)) {
        if (update_ready_mask)
            asset_ready_mask |= 1u << (asset->id - 1);
        return LINUX_DIRECT14_ASSET_CANONICAL_READY;
    }
    if (update_ready_mask)
        asset_ready_mask &= ~(1u << (asset->id - 1));
    return LINUX_DIRECT14_ASSET_CANONICAL_MISMATCH;

io_error:
    if (update_ready_mask)
        asset_ready_mask &= ~(1u << (asset->id - 1));
    return LINUX_DIRECT14_ASSET_CANONICAL_IO_ERROR;
}

static unsigned _asset_fail_clean(unsigned error)
{
    return _asset_cleanup_clean() ? error :
        LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
}

void exo_usb_linux_direct14_assets_set_gate(bool (*can_stage)(void))
{
    asset_can_stage = can_stage;
}

void exo_usb_linux_direct14_assets_drop(void)
{
    if (!linux_direct14_asset_session_needs_cleanup(&asset_session,
            asset_file_open, asset_mount_owned))
        return;
    (void)_asset_cleanup_clean();
}

bool exo_usb_linux_direct14_assets_idle(void)
{
    return linux_direct14_asset_session_safe_for_start(&asset_session) &&
        !asset_file_open && !asset_mount_owned;
}

bool exo_usb_linux_direct14_assets_ready(void)
{
    return asset_ready_mask == LD14_ASSET_READY_MASK &&
        exo_usb_linux_direct14_assets_idle() && _asset_gate_open();
}

static size_t _asset_write_status(const struct linux_direct14_asset *asset,
    enum linux_direct14_asset_canonical_state canonical,
    const u8 actual[32], u8 *out, size_t capacity)
{
    if (!out || capacity < LINUX_DIRECT14_ASSET_STATUS_BYTES)
        return 0;
    const u32 flags = (_asset_gate_open() ? 1u : 0u) |
        (exo_usb_linux_direct14_assets_ready() ? 2u : 0u);
    const u32 fields[] = {
        LINUX_DIRECT14_ASSET_PROTOCOL_VERSION, asset->id, canonical,
        linux_direct14_asset_wire_session_state(&asset_session),
        asset_session.asset_id, asset_session.received, asset->size, flags
    };
    for (unsigned i = 0; i < sizeof fields / sizeof fields[0]; ++i)
        exo_cmd_put(out + 4 * i, fields[i]);
    memcpy(out + 32, asset->sha256, 32);
    memcpy(out + 64, actual, 32);
    return LINUX_DIRECT14_ASSET_STATUS_BYTES;
}

size_t exo_usb_linux_direct14_asset_status(u32 asset_id, u8 *out,
    size_t capacity)
{
    const struct linux_direct14_asset *asset =
        linux_direct14_asset_by_id(asset_id);
    if (!asset || !_asset_gate_open())
        return 0;
    u8 actual[32] __attribute__((aligned(16))) = { 0 };
    enum linux_direct14_asset_canonical_state canonical;
    if (!linux_direct14_asset_session_safe_for_start(&asset_session)) {
        canonical = asset_ready_mask & (1u << (asset_id - 1)) ?
            LINUX_DIRECT14_ASSET_CANONICAL_READY :
            LINUX_DIRECT14_ASSET_CANONICAL_MISSING;
        if (canonical == LINUX_DIRECT14_ASSET_CANONICAL_READY)
            memcpy(actual, asset->sha256, 32);
        return _asset_write_status(asset, canonical, actual, out, capacity);
    }
    if (!_asset_mount())
        return 0;
    canonical = _asset_scan(asset, asset->path, actual, true);
    if (!_asset_unmount()) {
        linux_direct14_asset_session_uncertain(&asset_session);
        canonical = LINUX_DIRECT14_ASSET_CANONICAL_IO_ERROR;
        memset(actual, 0, sizeof actual);
    }
    return _asset_write_status(asset, canonical, actual, out, capacity);
}

unsigned exo_usb_linux_direct14_asset_begin(u32 asset_id, u32 *receipt,
    u32 *size)
{
    const struct linux_direct14_asset *asset =
        linux_direct14_asset_by_id(asset_id);
    if (!asset || !receipt || !size)
        return LINUX_DIRECT14_ASSET_RESULT_BAD_ARGUMENT;
    *receipt = LD14_ASSET_RECEIPT_IDLE;
    *size = asset->size;
    if (!_asset_gate_open())
        return LINUX_DIRECT14_ASSET_RESULT_NOT_TRIAL;
    if (!linux_direct14_asset_session_safe_for_start(&asset_session))
        return asset_session.phase == LINUX_DIRECT14_ASSET_PHASE_UNCERTAIN ?
            LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN :
            LINUX_DIRECT14_ASSET_RESULT_SESSION_BUSY;
    if (!_asset_mount())
        return LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO;

    u8 actual[32] __attribute__((aligned(16)));
    enum linux_direct14_asset_canonical_state canonical =
        _asset_scan(asset, asset->path, actual, true);
    enum linux_direct14_asset_result begin =
        linux_direct14_asset_session_begin(&asset_session, asset_id, 1, 1,
            canonical);
    if (begin == LINUX_DIRECT14_ASSET_RESULT_CANONICAL_READY) {
        if (!_asset_unmount()) {
            linux_direct14_asset_session_uncertain(&asset_session);
            return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
        }
        *receipt = LD14_ASSET_RECEIPT_READY;
        return LINUX_DIRECT14_ASSET_RESULT_OK;
    }
    if (begin != LINUX_DIRECT14_ASSET_RESULT_OK) {
        if (!_asset_unmount()) {
            linux_direct14_asset_session_uncertain(&asset_session);
            return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
        }
        return begin == LINUX_DIRECT14_ASSET_RESULT_CANONICAL_MISMATCH ?
            begin : LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO;
    }

    FRESULT result = f_mkdir("skrillex");
    if (result != FR_OK && result != FR_EXIST)
        return _asset_fail_clean(LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO);
    FILINFO info;
    result = f_stat(asset->part_path, &info);
    if (result == FR_OK)
        result = f_unlink(asset->part_path);
    else if (result == FR_NO_FILE)
        result = FR_OK;
    if (result != FR_OK)
        return _asset_fail_clean(LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO);
    result = f_open(&asset_file, asset->part_path,
        FA_WRITE | FA_CREATE_NEW);
    if (result != FR_OK)
        return _asset_fail_clean(LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO);
    asset_file_open = true;
    *receipt = LD14_ASSET_RECEIPT_WRITING;
    return LINUX_DIRECT14_ASSET_RESULT_OK;
}

unsigned exo_usb_linux_direct14_asset_data(u32 offset, const u8 *data,
    size_t bytes, u32 *received, u32 *size)
{
    if (!data || !received || !size)
        return LINUX_DIRECT14_ASSET_RESULT_BAD_ARGUMENT;
    enum linux_direct14_asset_result allowed =
        linux_direct14_asset_chunk_allowed(&asset_session,
            asset_session.asset_id, offset, bytes);
    if (allowed != LINUX_DIRECT14_ASSET_RESULT_OK)
        return allowed;
    if (!_asset_gate_open() || !asset_file_open || !asset_mount_owned)
        return _asset_fail_clean(LINUX_DIRECT14_ASSET_RESULT_JOB_BUSY);
    UINT wrote = 0;
    FRESULT result = f_write(&asset_file, data, (UINT)bytes, &wrote);
    if (result != FR_OK || wrote != bytes)
        return _asset_fail_clean(LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO);
    allowed = linux_direct14_asset_chunk_commit(&asset_session,
        asset_session.asset_id, offset, bytes);
    if (allowed != LINUX_DIRECT14_ASSET_RESULT_OK) {
        linux_direct14_asset_session_uncertain(&asset_session);
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    }
    *received = asset_session.received;
    *size = asset_session.expected;
    return LINUX_DIRECT14_ASSET_RESULT_OK;
}

unsigned exo_usb_linux_direct14_asset_finish(u32 asset_id, u32 *receipt,
    u32 *size)
{
    const struct linux_direct14_asset *asset =
        linux_direct14_asset_by_id(asset_id);
    if (!asset || !receipt || !size)
        return LINUX_DIRECT14_ASSET_RESULT_BAD_ARGUMENT;
    *receipt = LD14_ASSET_RECEIPT_IDLE;
    *size = asset->size;
    if (!_asset_gate_open() || !asset_file_open || !asset_mount_owned)
        return _asset_fail_clean(LINUX_DIRECT14_ASSET_RESULT_JOB_BUSY);
    if (asset_session.asset_id != asset_id ||
        asset_session.phase != LINUX_DIRECT14_ASSET_PHASE_WRITING)
        return LINUX_DIRECT14_ASSET_RESULT_WRONG_PHASE;
    if (asset_session.received != asset_session.expected)
        return LINUX_DIRECT14_ASSET_RESULT_WRONG_SIZE;

    if (f_sync(&asset_file) != FR_OK ||
        linux_direct14_asset_advance(&asset_session,
            LINUX_DIRECT14_ASSET_PHASE_WRITING,
            LINUX_DIRECT14_ASSET_PHASE_SYNCED) !=
            LINUX_DIRECT14_ASSET_RESULT_OK) {
        linux_direct14_asset_session_uncertain(&asset_session);
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    }
    if (!_asset_close() ||
        linux_direct14_asset_advance(&asset_session,
            LINUX_DIRECT14_ASSET_PHASE_SYNCED,
            LINUX_DIRECT14_ASSET_PHASE_CLOSED) !=
            LINUX_DIRECT14_ASSET_RESULT_OK) {
        linux_direct14_asset_session_uncertain(&asset_session);
        (void)_asset_unmount();
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    }

    u8 actual[32] __attribute__((aligned(16)));
    enum linux_direct14_asset_canonical_state state =
        _asset_scan(asset, asset->part_path, actual, false);
    if (state != LINUX_DIRECT14_ASSET_CANONICAL_READY)
        return _asset_fail_clean(state ==
            LINUX_DIRECT14_ASSET_CANONICAL_MISMATCH ?
            LINUX_DIRECT14_ASSET_RESULT_HASH_MISMATCH :
            LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO);
    if (linux_direct14_asset_advance(&asset_session,
            LINUX_DIRECT14_ASSET_PHASE_CLOSED,
            LINUX_DIRECT14_ASSET_PHASE_VERIFIED) !=
            LINUX_DIRECT14_ASSET_RESULT_OK) {
        linux_direct14_asset_session_uncertain(&asset_session);
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    }

    state = _asset_scan(asset, asset->path, actual, true);
    if (state != LINUX_DIRECT14_ASSET_CANONICAL_MISSING) {
        unsigned error = LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO;
        if (state == LINUX_DIRECT14_ASSET_CANONICAL_READY)
            error = LINUX_DIRECT14_ASSET_RESULT_CANONICAL_READY;
        else if (state == LINUX_DIRECT14_ASSET_CANONICAL_MISMATCH)
            error = LINUX_DIRECT14_ASSET_RESULT_CANONICAL_MISMATCH;
        return _asset_fail_clean(error);
    }
    if (f_rename(asset->part_path, asset->path) != FR_OK) {
        linux_direct14_asset_session_uncertain(&asset_session);
        (void)_asset_unmount();
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    }
    if (linux_direct14_asset_advance(&asset_session,
            LINUX_DIRECT14_ASSET_PHASE_VERIFIED,
            LINUX_DIRECT14_ASSET_PHASE_RENAMED) !=
            LINUX_DIRECT14_ASSET_RESULT_OK) {
        linux_direct14_asset_session_uncertain(&asset_session);
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    }
    state = _asset_scan(asset, asset->path, actual, true);
    if (state != LINUX_DIRECT14_ASSET_CANONICAL_READY ||
        linux_direct14_asset_advance(&asset_session,
            LINUX_DIRECT14_ASSET_PHASE_RENAMED,
            LINUX_DIRECT14_ASSET_PHASE_REVERIFIED) !=
            LINUX_DIRECT14_ASSET_RESULT_OK) {
        linux_direct14_asset_session_uncertain(&asset_session);
        (void)_asset_unmount();
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    }
    if (!_asset_unmount() ||
        linux_direct14_asset_session_publish(&asset_session) !=
            LINUX_DIRECT14_ASSET_RESULT_OK) {
        linux_direct14_asset_session_uncertain(&asset_session);
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    }
    *receipt = LD14_ASSET_RECEIPT_READY;
    return LINUX_DIRECT14_ASSET_RESULT_OK;
}

unsigned exo_usb_linux_direct14_asset_abort(u32 *previous_asset)
{
    if (!previous_asset)
        return LINUX_DIRECT14_ASSET_RESULT_BAD_ARGUMENT;
    *previous_asset = asset_session.asset_id;
    if (!linux_direct14_asset_session_needs_cleanup(&asset_session,
            asset_file_open, asset_mount_owned))
        return LINUX_DIRECT14_ASSET_RESULT_OK;
    if (asset_session.phase == LINUX_DIRECT14_ASSET_PHASE_UNCERTAIN) {
        (void)_asset_close();
        (void)_asset_unmount();
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    }
    if (!_asset_cleanup_clean())
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    return LINUX_DIRECT14_ASSET_RESULT_OK;
}

#endif
