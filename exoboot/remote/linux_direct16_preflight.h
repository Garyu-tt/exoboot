/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_REMOTE_LINUX_DIRECT16_PREFLIGHT_H
#define EXOBOOT_REMOTE_LINUX_DIRECT16_PREFLIGHT_H

#include "linux_direct16.h"
#include "linux_direct14_lab.h"
#include "../../bdk/usb/usb_session.h"
#include "../core/linux_direct16_reservations.h"
#include "../../bootloader/skrillex_linux_direct16_platform.h"

extern bool nyx_payload_chainloader_is_inactive(void);

struct exo_ld16_exclusions {
    uint64_t dram_end;
    struct skr_r228_profile13_physical_span active[EXO_LD16_MAX_ACTIVE];
    size_t active_count;
};

/* Pure geometry diagnostic for an immutable plan and independent observations.
 * MATCH means the request fits the sampled DRAM and avoids known exclusions.
 * It does not attest visibility of MC fields or grant access to any byte.
 * Publish only exclusions, never owner receipts or a launchable mailbox. */
static inline enum exo_ld16_check exo_ld16_check_geometry(
    const struct exo_ld16_plan *plan, const struct exo_ld16_mc_snapshot *mc,
    const struct skr_r228_profile13_physical_span *active, size_t active_count,
    struct exo_ld16_exclusions *out)
{
    if (!out || (active_count && !active))
        return EXO_LD16_CONTRACT;
    struct exo_ld16_reservations reserved;
    enum exo_ld16_check result = exo_ld16_decode_reservations(mc, &reserved);
    if (result != EXO_LD16_MATCH)
        return result;
    if (active_count > EXO_LD16_MAX_ACTIVE - reserved.active_count)
        return EXO_LD16_UNCONFIRMED;
    for (size_t i = 0; i < active_count; ++i)
        if (active[i].begin >= active[i].end)
            return EXO_LD16_RANGE;

    /* Reuse ABI2 checks for all sums, alignment, overlap, guest holes,
     * minimum capacity, and the no-storage contract. Never publish scratch. */
    uint32_t request[EXO_LD16_INPUT_WORDS];
    result = exo_ld16_build_request(plan, request);
    if (result != EXO_LD16_MATCH)
        return result;

    struct exo_ld16_exclusions combined = { .dram_end = reserved.dram_end };
    for (size_t i = 0; i < reserved.active_count; ++i)
        combined.active[combined.active_count++] = reserved.active[i];
    for (size_t i = 0; i < active_count; ++i)
        combined.active[combined.active_count++] = active[i];

    const struct exo_ld16_asset fixed[EXO_LD16_FIXED_SPANS] = {
        { PSTORE_ADDR + PSTORE_SZ, SZ_2M, SZ_2M },
        { PSTORE_ADDR + PSTORE_SZ + SZ_2M, SZ_8M, SZ_8M },
        plan->kernel, plan->initramfs
    };
    for (size_t i = 0; i < EXO_LD16_FIXED_SPANS + plan->bank_count; ++i) {
        const int guest = i >= EXO_LD16_FIXED_SPANS;
        const struct exo_ld16_bank *bank = guest ? plan->banks + (i - EXO_LD16_FIXED_SPANS) : NULL;
        const uint64_t address = guest ? bank->backing_physical : fixed[i].address;
        const uint64_t bytes = guest ? bank->bytes : fixed[i].reservation;
        struct skr_r228_profile13_physical_span span;
        if (guest && address >= SKR_R228_PROFILE13_PHYSICAL_END) {
            /* A57 guest backing only. Do not truncate to a BPMP pointer. */
            if (address >= combined.dram_end || bytes > combined.dram_end - address)
                return EXO_LD16_RANGE;
            span.begin = address;
            span.end = address + bytes;
        } else {
            /* Includes crossing 4 GiB from below, and every fixed asset. */
            result = exo_ld16_physical_span(address, bytes, guest, &span);
            if (result != EXO_LD16_MATCH)
                return result;
        }
        for (size_t j = 0; j < combined.active_count; ++j)
            if (skr_r228_profile13_spans_overlap(&span, &combined.active[j]))
                return EXO_LD16_ACTIVE;
    }
    *out = combined;
    return EXO_LD16_MATCH;
}

/* Read-only board adapter. Recheck the unmodified ownership policy with
 * Profile13's live BDK predicates. In particular, unverified high banks
 * still fail that policy even after a successful geometry diagnostic. */
static inline enum exo_ld16_check exo_ld16_preflight(
    const struct exo_ld16_plan *plan, const struct exo_ld16_mc_snapshot *mc,
    const struct exo_ld16_observation *owner)
{
    if (!owner)
        return EXO_LD16_UNCONFIRMED;
    struct exo_ld16_exclusions combined;
    enum exo_ld16_check result = exo_ld16_check_geometry(
        plan, mc, owner->active, owner->active_count, &combined);
    if (result != EXO_LD16_MATCH)
        return result;
    /* A cached USB report cannot prove present ownership. Use the same
     * live gate as Profile14, retaining the owner's independent claims. */
    if (!exo_usb_phy_available(&exo_usb_gadget_session) ||
        !linux_direct14_lab_ownership_allowed(
            exo_usb_gadget_session.owner == EXO_USB_NONE,
            exo_usb_gadget_session.phase == EXO_USB_IDLE,
            usb_device_dma_is_quiesced(), nyx_payload_chainloader_is_inactive()))
        return EXO_LD16_UNCONFIRMED;
    struct exo_ld16_observation observed = *owner;
    observed.active = combined.active;
    observed.active_count = combined.active_count;
    return exo_ld16_check_platform(plan, &observed);
}

#endif
