/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT16_INPUTS_H
#define EXOBOOT_LINUX_DIRECT16_INPUTS_H
#include "skrillex_linux_direct16_sd.h"
#include "../exoboot/core/sha256_stream.h"
#include "skrillex_r228_profile13_layout.h"

#ifndef EXO_LD16_RAM_GUARD
#error "The input reader must fence the RAM disk driver"
#endif

/* #1523 diagnostic archive. These two names never alias Profile14.
 * No path or hash comes from a management request. */
#define EXO_LD16_KERNEL_PATH "0:/skrillex/ld16-1523-bzImage.bin"
#define EXO_LD16_INITRAMFS_PATH "0:/skrillex/ld16-1523-initramfs.gz"
enum { LD16_INPUT_VERIFIED = 1, LD16_INPUT_MISSING, LD16_INPUT_SIZE,
       LD16_INPUT_HASH, LD16_INPUT_CHUNK = 65536 };
struct exo_ld16_input_result {
    uint32_t code, size;
    uint8_t sha256[32];
};
struct exo_ld16_input {
    const char *path;
    uint32_t size;
    uint8_t sha256[32];
};
static const struct exo_ld16_input ld16_inputs[2] = {
    { EXO_LD16_KERNEL_PATH, 15128968, {
        0xfc, 0x6f, 0x2a, 0x37, 0xb8, 0xda, 0xff, 0xf4,
        0x6a, 0xc1, 0xff, 0x66, 0x36, 0x15, 0x03, 0xb1,
        0xf6, 0xee, 0xab, 0x0e, 0x2d, 0xf6, 0x80, 0x44,
        0x72, 0x99, 0x23, 0x5b, 0x7d, 0x64, 0x53, 0xbe
    } },
    { EXO_LD16_INITRAMFS_PATH, 209, {
        0xb1, 0x6d, 0xe6, 0xeb, 0x52, 0x65, 0x1e, 0x62,
        0xbd, 0x36, 0x33, 0x83, 0xc1, 0xe5, 0xf6, 0xd7,
        0xbc, 0x33, 0xf9, 0x38, 0x6e, 0xe8, 0x30, 0x50,
        0xfe, 0x31, 0xd8, 0x86, 0xb6, 0xee, 0xc8, 0x5d
    } }
};

#ifdef EXO_LD16_RETAIN
#include "../bdk/storage/ld16_hold.h"
#include "skrillex_linux_direct16_retain.h"
#endif

static inline int ld16_input_current(const struct exo_ld16_sd_stage *stage)
{
    return ram_disk_guard_held(stage->ram_ticket) &&
        sd_ld16_readonly_active() && sd_fat_current(&stage->ticket) &&
        !sd_fs.wflag && !(sd_fs.fsi_flag & 1) && exo_ld16_sd_exclusive_window();
}

/* Synchronous, serialized Nyx task. Do not interleave other SE users.
 * Check the same FatFs generation before and after every operation.
 * An error with a live handle leaves its storage valid in quarantine. */
static inline int ld16_read_input(const struct exo_ld16_sd_stage *stage,
    const struct exo_sha256_stream_ops *ops, const struct exo_ld16_input *input,
    struct exo_ld16_input_result *result)
{
    static FIL file;
    static uint8_t scratch[LD16_INPUT_CHUNK] __attribute__((aligned(64)));
    _Static_assert(LD16_INPUT_CHUNK <= EXO_SHA256_STREAM_MAX_CHUNK &&
        LD16_INPUT_CHUNK % EXO_SHA256_STREAM_BLOCK_BYTES == 0, "SE block");
    if (!ld16_input_current(stage) || sd_fs.open_handles) return 0;
    FRESULT fr = f_open(&file, input->path, FA_READ | FA_OPEN_EXISTING);
    if (!ld16_input_current(stage)) return 0;
    if (fr == FR_NO_FILE || fr == FR_NO_PATH) {
        result->code = LD16_INPUT_MISSING;
        return !sd_fs.open_handles;
    }
    if (fr != FR_OK || sd_fs.open_handles != 1) return 0;
    const FSIZE_t bytes = f_size(&file);
    if (!ld16_input_current(stage) || bytes > UINT32_MAX) return 0;
    result->size = (uint32_t)bytes;
    result->code = LD16_INPUT_SIZE;
    if (bytes == input->size) {
        uint32_t remaining = input->size;
        while (remaining) {
            UINT got = 0;
            const uint32_t n = remaining > sizeof scratch ? sizeof scratch : remaining;
            if (!ld16_input_current(stage)) return 0;
            fr = f_read(&file, scratch, n, &got);
            if (!ld16_input_current(stage) || fr != FR_OK || got != n) return 0;
            int rc;
            if (n == input->size)
                rc = ops->oneshot(ops->context, result->sha256, scratch, n);
            else if (remaining == input->size)
                rc = ops->partial_start(ops->context, result->sha256, scratch, n);
            else if (n == remaining)
                rc = ops->partial_end(ops->context, result->sha256, input->size, scratch, n);
            else
                rc = ops->partial_update(ops->context, result->sha256, scratch, n);
            if (rc || !ld16_input_current(stage)) return 0;
#ifdef EXO_LD16_RETAIN
            if (!ld16_retain_piece(stage->ram_ticket,input,input->size-remaining,scratch,n)) return 0;
#endif
            remaining -= n;
        }
        result->code = skr_r228_profile13_digest_matches(result->sha256, input->sha256)
            ? LD16_INPUT_VERIFIED : LD16_INPUT_HASH;
    }
    if (!ld16_input_current(stage)) return 0;
    fr = f_close(&file);
    return ld16_input_current(stage) && fr == FR_OK && !sd_fs.open_handles;
}

#ifdef EXO_LD16_WINDOW
/* Diagnostic observer only. It must never alter storage cleanup. */
void ld16_observe_window(unsigned phase, u32 ticket);
#endif
#ifdef EXO_LD16_HOLD
int ld16_measure_hold(u32 ticket);
#endif

/* A cleanly retired scan can still report a missing or mismatched file.
 * No image has been staged and no memory grant is produced. */
static inline int exo_ld16_verify_inputs(struct exo_ld16_sd_stage *stage,
    const struct exo_sha256_stream_ops *ops, struct exo_ld16_input_result out[2])
{
    struct exo_ld16_input_result result[2] = {0};
    if (!stage || !out || stage->quarantined || stage->ticket.generation || stage->ram_ticket ||
        !exo_sha256_stream_ops_valid(ops) || !exo_ld16_sd_exclusive_window()) return 0;
    /* Exclude re-entry through ram_disk_init for this serialized scan only.
     * No range is granted by this ticket. Do not release on uncertain I/O. */
    stage->ram_ticket = ram_disk_guard_begin();
    if (!stage->ram_ticket) return 0;
    if (!sd_ld16_readonly_begin()) {
        if (ram_disk_guard_end(stage->ram_ticket)) stage->ram_ticket = 0;
        else stage->quarantined = 1;
        return 0;
    }
#ifdef EXO_LD16_WINDOW
    ld16_observe_window(0, stage->ram_ticket);
#ifdef EXO_LD16_RETAIN
    ld16_retain_begin(stage->ram_ticket,ops);
#endif
#endif
    if (sd_fat_begin(&stage->ticket) != 1 ||
        !ld16_read_input(stage, ops, &ld16_inputs[0], &result[0]) ||
        !ld16_read_input(stage, ops, &ld16_inputs[1], &result[1]) ||
        !ld16_input_current(stage) || sd_fs.open_handles ||
        exo_ld16_finish_sd(stage) != EXO_LD16_SD_RETIRED ||
        !ram_disk_guard_held(stage->ram_ticket)) {
        stage->quarantined = 1;
        return 0;
    }
#ifdef EXO_LD16_WINDOW
    ld16_observe_window(1, stage->ram_ticket);
#endif
#ifdef EXO_LD16_HOLD
    if (result[0].code == LD16_INPUT_VERIFIED && result[1].code == LD16_INPUT_VERIFIED &&
        !ld16_measure_hold(stage->ram_ticket)) {
        stage->quarantined = 1;
        return 0;
    }
#endif
    if (!sd_ld16_readonly_end() || !ram_disk_guard_end(stage->ram_ticket)) {
        stage->quarantined = 1;
        return 0;
    }
#ifdef EXO_LD16_RETAIN
    ld16_retain_finish();
#endif
    stage->ram_ticket = 0;
    out[0] = result[0];
    out[1] = result[1];
    return 1;
}
#endif
