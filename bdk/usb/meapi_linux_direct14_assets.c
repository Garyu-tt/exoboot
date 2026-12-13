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
#include "../../exoboot/remote/linux_direct14_ticket.h"
#include "../../exoboot/remote/meapi_admin.h"
#include "../../exoboot/remote/usb_command.h"

#ifdef EXO_R228_PROFILE14_LAB

#if !defined(FF_SD_MOUNT_FENCE) || !FF_SD_MOUNT_FENCE
#error EXO_R228_PROFILE14_LAB requires FF_SD_MOUNT_FENCE=1
#endif

enum {
    LD14_ASSET_RECEIPT_IDLE = 0,
    LD14_ASSET_RECEIPT_WRITING = 1,
    LD14_ASSET_RECEIPT_READY = 2,
    LD14_ASSET_READY_MASK = 7
};

static struct linux_direct14_asset_session asset_session;
struct asset_target_ticket {
    struct sd_fat_ticket physical;
    struct linux_direct14_ticket lifetime;
};
static struct asset_target_ticket asset_stage_ticket, asset_status_ticket;
static FIL asset_file, asset_scan_file;
static bool asset_file_open, asset_scan_file_open;
static struct asset_target_ticket *asset_scan_owner;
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

static int _asset_sd_begin(void *opaque, uint64_t *generation)
{
    struct asset_target_ticket *ticket = opaque;
    int result = sd_fat_begin(&ticket->physical);
    if (result == 1)
        *generation = ticket->physical.generation;
    return result;
}

static int _asset_sd_current(void *opaque, uint64_t generation)
{
    struct asset_target_ticket *ticket = opaque;
    return generation && generation == ticket->physical.generation &&
        sd_fat_current(&ticket->physical);
}

static int _asset_sd_end(void *opaque, uint64_t generation)
{
    struct asset_target_ticket *ticket = opaque;
    if (!generation || generation != ticket->physical.generation ||
        !sd_fat_end(&ticket->physical))
        return 0;
    /* The physical token is evidence until checked retirement succeeds. */
    ticket->physical = (struct sd_fat_ticket){ 0 };
    return 1;
}

static struct linux_direct14_ticket_ops
_asset_ticket_ops(struct asset_target_ticket *ticket)
{
    const struct linux_direct14_ticket_ops result = {
        _asset_sd_begin, _asset_sd_current, _asset_sd_end, ticket
    };
    return result;
}

static bool _asset_ticket_owned(const struct asset_target_ticket *ticket)
{
    return ticket->physical.generation ||
        !linux_direct14_ticket_empty(&ticket->lifetime);
}

static int _asset_ticket_begin(struct asset_target_ticket *ticket)
{
    if (!_asset_gate_open() || _asset_ticket_owned(ticket) ||
        _asset_ticket_owned(ticket == &asset_stage_ticket ?
            &asset_status_ticket : &asset_stage_ticket) ||
        asset_file_open || asset_scan_file_open)
        return 0;
    /* Every fixed scratch address is inside the RAM-disk window. */
    if (ram_disk_deinit() || ram_disk_is_active())
        return 0;
    struct linux_direct14_ticket_ops storage = _asset_ticket_ops(ticket);
    int result = linux_direct14_ticket_begin(&ticket->lifetime, &storage);
    if (result < 0)
        linux_direct14_asset_session_uncertain(&asset_session);
    return result;
}

static bool _asset_ticket_current(struct asset_target_ticket *ticket)
{
    struct linux_direct14_ticket_ops storage = _asset_ticket_ops(ticket);
    if (linux_direct14_ticket_current(&ticket->lifetime, &storage))
        return true;
    linux_direct14_asset_session_uncertain(&asset_session);
    return false;
}

static bool _asset_ticket_end(struct asset_target_ticket *ticket)
{
    if (!_asset_ticket_owned(ticket))
        return true;
    struct linux_direct14_ticket_ops storage = _asset_ticket_ops(ticket);
    if (linux_direct14_ticket_end(&ticket->lifetime, &storage))
        return true;
    linux_direct14_asset_session_uncertain(&asset_session);
    return false;
}

/* BEGIN LD14_TICKETED_FAT_ADAPTER. Every target FatFS operation is bounded
 * by current checks. Offset/phase publication happens only after these
 * helpers return success, including the post-operation observation. */
static FRESULT _asset_f_open(struct asset_target_ticket *ticket, FIL *file,
    const char *path, BYTE mode, bool *opened)
{
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    FRESULT result = f_open(file, path, mode);
    if (result == FR_OK)
        *opened = true;
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    return result;
}

static FRESULT _asset_f_close(struct asset_target_ticket *ticket, FIL *file,
    bool *opened)
{
    if (!*opened)
        return FR_OK;
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    FRESULT result = f_close(file);
    if (result == FR_OK)
        *opened = false;
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    return result;
}

static FRESULT _asset_f_size(struct asset_target_ticket *ticket, FIL *file,
    u32 *size)
{
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    FSIZE_t value = f_size(file);
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    if (value > UINT32_MAX)
        return FR_INVALID_PARAMETER;
    *size = (u32)value;
    return FR_OK;
}

static FRESULT _asset_f_read(struct asset_target_ticket *ticket, FIL *file,
    void *buffer, UINT bytes, UINT *read)
{
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    FRESULT result = f_read(file, buffer, bytes, read);
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    return result;
}

static FRESULT _asset_f_write(struct asset_target_ticket *ticket, FIL *file,
    const void *buffer, UINT bytes, UINT *written)
{
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    FRESULT result = f_write(file, buffer, bytes, written);
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    return result;
}

static FRESULT _asset_f_sync(struct asset_target_ticket *ticket, FIL *file)
{
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    FRESULT result = f_sync(file);
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    return result;
}

static FRESULT _asset_f_mkdir(struct asset_target_ticket *ticket,
    const char *path)
{
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    FRESULT result = f_mkdir(path);
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    return result;
}

static FRESULT _asset_f_stat(struct asset_target_ticket *ticket,
    const char *path, FILINFO *info)
{
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    FRESULT result = f_stat(path, info);
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    return result;
}

static FRESULT _asset_f_unlink(struct asset_target_ticket *ticket,
    const char *path)
{
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    FRESULT result = f_unlink(path);
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    return result;
}

static FRESULT _asset_f_rename(struct asset_target_ticket *ticket,
    const char *from, const char *to)
{
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    FRESULT result = f_rename(from, to);
    if (!_asset_ticket_current(ticket))
        return FR_NOT_READY;
    return result;
}
/* END LD14_TICKETED_FAT_ADAPTER. */

static bool _asset_close(void)
{
    if (!asset_file_open)
        return true;
    FRESULT result = _asset_f_close(&asset_stage_ticket, &asset_file,
        &asset_file_open);
    if (result == FR_OK)
        return true;
    linux_direct14_asset_session_uncertain(&asset_session);
    return false;
}

static bool _asset_scan_close(void)
{
    if (!asset_scan_file_open)
        return true;
    if (!asset_scan_owner) {
        linux_direct14_asset_session_uncertain(&asset_session);
        return false;
    }
    FRESULT result = _asset_f_close(asset_scan_owner, &asset_scan_file,
        &asset_scan_file_open);
    if (!asset_scan_file_open)
        asset_scan_owner = NULL;
    if (result == FR_OK)
        return true;
    linux_direct14_asset_session_uncertain(&asset_session);
    return false;
}

static bool _asset_cleanup_clean(void)
{
    bool clean = _asset_close();
    if (!_asset_scan_close())
        clean = false;
    if (!_asset_ticket_end(&asset_status_ticket))
        clean = false;
    if (!_asset_ticket_end(&asset_stage_ticket))
        clean = false;
    if (!clean || asset_session.phase ==
            LINUX_DIRECT14_ASSET_PHASE_UNCERTAIN) {
        linux_direct14_asset_session_uncertain(&asset_session);
        return false;
    }
    return linux_direct14_asset_session_cancel_clean(&asset_session) ==
        LINUX_DIRECT14_ASSET_RESULT_OK;
}

static enum linux_direct14_asset_canonical_state
_asset_scan(struct asset_target_ticket *ticket,
    const struct linux_direct14_asset *asset, const char *path,
    u8 actual[32], bool update_ready_mask)
{
    UINT got = 0;
    u32 file_size = 0;
    memset(actual, 0, 32);
    if (asset_scan_file_open || asset_scan_owner) {
        linux_direct14_asset_session_uncertain(&asset_session);
        goto io_error;
    }
    asset_scan_owner = ticket;
    FRESULT result = _asset_f_open(ticket, &asset_scan_file, path,
        FA_READ | FA_OPEN_EXISTING, &asset_scan_file_open);
    if (!asset_scan_file_open)
        asset_scan_owner = NULL;
    if (result == FR_NO_FILE) {
        if (update_ready_mask)
            asset_ready_mask &= ~(1u << (asset->id - 1));
        return LINUX_DIRECT14_ASSET_CANONICAL_MISSING;
    }
    if (result != FR_OK)
        goto io_error;
    result = _asset_f_size(ticket, &asset_scan_file, &file_size);
    if (result != FR_OK)
        goto io_error;
    if (file_size != asset->size) {
        bool closed = _asset_scan_close();
        if (update_ready_mask)
            asset_ready_mask &= ~(1u << (asset->id - 1));
        return closed ? LINUX_DIRECT14_ASSET_CANONICAL_MISMATCH :
            LINUX_DIRECT14_ASSET_CANONICAL_IO_ERROR;
    }
    void *scratch = _asset_scratch(asset);
    if (!scratch)
        goto io_error;
    result = _asset_f_read(ticket, &asset_scan_file, scratch, asset->size,
        &got);
    bool closed = _asset_scan_close();
    if (result != FR_OK || !closed || got != asset->size ||
        !_asset_ticket_current(ticket))
        goto io_error;
    int hash_result = exo_sha256_stream_memory(actual, scratch, asset->size,
        &asset_sha_ops);
    if (hash_result || !_asset_ticket_current(ticket))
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
    if (asset_scan_file_open)
        (void)_asset_scan_close();
    if (update_ready_mask)
        asset_ready_mask &= ~(1u << (asset->id - 1));
    return LINUX_DIRECT14_ASSET_CANONICAL_IO_ERROR;
}

static unsigned _asset_fail_clean(unsigned error)
{
    return _asset_cleanup_clean() ? error :
        LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
}

static unsigned _asset_quarantine(void)
{
    linux_direct14_asset_session_uncertain(&asset_session);
    /* Close and retire only while the retained ticket still proves current.
     * The logical session remains quarantined even after clean retirement. */
    (void)_asset_cleanup_clean();
    return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
}

void exo_usb_linux_direct14_assets_set_gate(bool (*can_stage)(void))
{
    asset_can_stage = can_stage;
}

void exo_usb_linux_direct14_assets_drop(void)
{
    if (!linux_direct14_asset_session_needs_cleanup(&asset_session,
            asset_file_open || asset_scan_file_open,
            _asset_ticket_owned(&asset_stage_ticket) ||
            _asset_ticket_owned(&asset_status_ticket)))
        return;
    (void)_asset_cleanup_clean();
}

bool exo_usb_linux_direct14_assets_idle(void)
{
    return linux_direct14_asset_session_safe_for_start(&asset_session) &&
        !asset_file_open && !asset_scan_file_open && !asset_scan_owner &&
        !_asset_ticket_owned(&asset_stage_ticket) &&
        !_asset_ticket_owned(&asset_status_ticket);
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
    if (!exo_usb_linux_direct14_assets_idle()) {
        if (asset_session.phase != LINUX_DIRECT14_ASSET_PHASE_UNCERTAIN &&
            _asset_ticket_owned(&asset_stage_ticket))
            (void)_asset_ticket_current(&asset_stage_ticket);
        canonical = asset_ready_mask & (1u << (asset_id - 1)) ?
            LINUX_DIRECT14_ASSET_CANONICAL_READY :
            LINUX_DIRECT14_ASSET_CANONICAL_MISSING;
        if (canonical == LINUX_DIRECT14_ASSET_CANONICAL_READY)
            memcpy(actual, asset->sha256, 32);
        return _asset_write_status(asset, canonical, actual, out, capacity);
    }
    int acquired = _asset_ticket_begin(&asset_status_ticket);
    if (acquired < 0) {
        canonical = LINUX_DIRECT14_ASSET_CANONICAL_IO_ERROR;
        return _asset_write_status(asset, canonical, actual, out, capacity);
    }
    if (!acquired)
        return 0;
    canonical = _asset_scan(&asset_status_ticket, asset, asset->path, actual,
        true);
    if (!_asset_cleanup_clean()) {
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
    if (!exo_usb_linux_direct14_assets_idle())
        return asset_session.phase == LINUX_DIRECT14_ASSET_PHASE_UNCERTAIN ?
            LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN :
            LINUX_DIRECT14_ASSET_RESULT_SESSION_BUSY;
    int acquired = _asset_ticket_begin(&asset_stage_ticket);
    if (acquired < 0)
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    if (!acquired)
        return LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO;

    u8 actual[32] __attribute__((aligned(16)));
    enum linux_direct14_asset_canonical_state canonical =
        _asset_scan(&asset_stage_ticket, asset, asset->path, actual, true);
    enum linux_direct14_asset_result begin =
        linux_direct14_asset_session_begin(&asset_session, asset_id, 1, 1,
            canonical);
    if (begin == LINUX_DIRECT14_ASSET_RESULT_CANONICAL_READY) {
        if (!_asset_cleanup_clean())
            return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
        *receipt = LD14_ASSET_RECEIPT_READY;
        return LINUX_DIRECT14_ASSET_RESULT_OK;
    }
    if (begin != LINUX_DIRECT14_ASSET_RESULT_OK) {
        if (!_asset_cleanup_clean())
            return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
        return begin == LINUX_DIRECT14_ASSET_RESULT_CANONICAL_MISMATCH ?
            begin : LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO;
    }

    FRESULT result = _asset_f_mkdir(&asset_stage_ticket, "skrillex");
    if (result != FR_OK && result != FR_EXIST)
        return _asset_fail_clean(LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO);
    FILINFO info;
    result = _asset_f_stat(&asset_stage_ticket, asset->part_path, &info);
    if (result == FR_OK)
        result = _asset_f_unlink(&asset_stage_ticket, asset->part_path);
    else if (result == FR_NO_FILE)
        result = FR_OK;
    if (result != FR_OK)
        return _asset_fail_clean(LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO);
    result = _asset_f_open(&asset_stage_ticket, &asset_file,
        asset->part_path, FA_WRITE | FA_CREATE_NEW, &asset_file_open);
    if (result != FR_OK)
        return _asset_fail_clean(LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO);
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
    if (!_asset_gate_open() || !asset_file_open ||
        !_asset_ticket_owned(&asset_stage_ticket))
        return _asset_fail_clean(LINUX_DIRECT14_ASSET_RESULT_JOB_BUSY);
    UINT wrote = 0;
    FRESULT result = _asset_f_write(&asset_stage_ticket, &asset_file, data,
        (UINT)bytes, &wrote);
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
    if (!_asset_gate_open() || !asset_file_open ||
        !_asset_ticket_owned(&asset_stage_ticket))
        return _asset_fail_clean(LINUX_DIRECT14_ASSET_RESULT_JOB_BUSY);
    if (!_asset_ticket_current(&asset_stage_ticket))
        return _asset_quarantine();
    if (asset_session.asset_id != asset_id ||
        asset_session.phase != LINUX_DIRECT14_ASSET_PHASE_WRITING)
        return LINUX_DIRECT14_ASSET_RESULT_WRONG_PHASE;
    if (asset_session.received != asset_session.expected)
        return LINUX_DIRECT14_ASSET_RESULT_WRONG_SIZE;

    if (_asset_f_sync(&asset_stage_ticket, &asset_file) != FR_OK ||
        linux_direct14_asset_advance(&asset_session,
            LINUX_DIRECT14_ASSET_PHASE_WRITING,
            LINUX_DIRECT14_ASSET_PHASE_SYNCED) !=
            LINUX_DIRECT14_ASSET_RESULT_OK) {
        return _asset_quarantine();
    }
    if (!_asset_close() ||
        linux_direct14_asset_advance(&asset_session,
            LINUX_DIRECT14_ASSET_PHASE_SYNCED,
            LINUX_DIRECT14_ASSET_PHASE_CLOSED) !=
            LINUX_DIRECT14_ASSET_RESULT_OK) {
        return _asset_quarantine();
    }

    u8 actual[32] __attribute__((aligned(16)));
    enum linux_direct14_asset_canonical_state state =
        _asset_scan(&asset_stage_ticket, asset, asset->part_path, actual,
            false);
    if (state != LINUX_DIRECT14_ASSET_CANONICAL_READY)
        return _asset_fail_clean(state ==
            LINUX_DIRECT14_ASSET_CANONICAL_MISMATCH ?
            LINUX_DIRECT14_ASSET_RESULT_HASH_MISMATCH :
            LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO);
    if (linux_direct14_asset_advance(&asset_session,
            LINUX_DIRECT14_ASSET_PHASE_CLOSED,
            LINUX_DIRECT14_ASSET_PHASE_VERIFIED) !=
            LINUX_DIRECT14_ASSET_RESULT_OK) {
        return _asset_quarantine();
    }

    state = _asset_scan(&asset_stage_ticket, asset, asset->path, actual, true);
    if (state != LINUX_DIRECT14_ASSET_CANONICAL_MISSING) {
        unsigned error = LINUX_DIRECT14_ASSET_RESULT_STORAGE_IO;
        if (state == LINUX_DIRECT14_ASSET_CANONICAL_READY)
            error = LINUX_DIRECT14_ASSET_RESULT_CANONICAL_READY;
        else if (state == LINUX_DIRECT14_ASSET_CANONICAL_MISMATCH)
            error = LINUX_DIRECT14_ASSET_RESULT_CANONICAL_MISMATCH;
        return _asset_fail_clean(error);
    }
    if (_asset_f_rename(&asset_stage_ticket, asset->part_path,
            asset->path) != FR_OK)
        return _asset_quarantine();
    if (linux_direct14_asset_advance(&asset_session,
            LINUX_DIRECT14_ASSET_PHASE_VERIFIED,
            LINUX_DIRECT14_ASSET_PHASE_RENAMED) !=
            LINUX_DIRECT14_ASSET_RESULT_OK) {
        return _asset_quarantine();
    }
    state = _asset_scan(&asset_stage_ticket, asset, asset->path, actual, true);
    if (state != LINUX_DIRECT14_ASSET_CANONICAL_READY ||
        linux_direct14_asset_advance(&asset_session,
            LINUX_DIRECT14_ASSET_PHASE_RENAMED,
            LINUX_DIRECT14_ASSET_PHASE_REVERIFIED) !=
            LINUX_DIRECT14_ASSET_RESULT_OK) {
        return _asset_quarantine();
    }
    if (!_asset_ticket_end(&asset_stage_ticket) ||
        linux_direct14_asset_session_publish(&asset_session) !=
            LINUX_DIRECT14_ASSET_RESULT_OK) {
        return _asset_quarantine();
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
            asset_file_open || asset_scan_file_open,
            _asset_ticket_owned(&asset_stage_ticket) ||
            _asset_ticket_owned(&asset_status_ticket)))
        return LINUX_DIRECT14_ASSET_RESULT_OK;
    if (asset_session.phase == LINUX_DIRECT14_ASSET_PHASE_UNCERTAIN) {
        (void)_asset_cleanup_clean();
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    }
    if (!_asset_cleanup_clean())
        return LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN;
    return LINUX_DIRECT14_ASSET_RESULT_OK;
}

#endif
