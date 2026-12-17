/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/remote/linux_direct16_preflight.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define HIGH UINT64_C(0x100000000)
#define TOP UINT64_C(0x180000000)
#define END (HIGH + EXO_LD16_MIN_RAM)

static const struct exo_ld16_mc_snapshot empty = {
    .present = EXO_LD16_MC_COMPLETE, .chip = GP_HIDREV_MAJOR_T210B01, .emem_cfg = 4096
};
static const struct exo_ld16_bank high = { 0, HIGH, EXO_LD16_MIN_RAM, 0, 0 };
static const struct exo_ld16_plan plan = {
    .generation = 1, .lease_generation = 17, .lease_digest = {0x42},
    .kernel = { 0xb4000000, 15128968, SZ_32M },
    .initramfs = { 0xb6000000, 209, SZ_2M },
    .banks = &high, .bank_count = 1
};

/* Synthetic BDK observations. No device access or destructive operations. */
static unsigned busy, seen;
struct exo_usb_session exo_usb_gadget_session;
static bool chain_active;
bool nyx_payload_chainloader_is_inactive(void) { return !chain_active; }
bool ram_disk_is_active(void) { seen |= 1; return (busy & 1) != 0; }
bool sd_is_quiesced(void) { seen |= 2; return !(busy & 2); }
bool emmc_is_quiesced(void) { seen |= 4; return !(busy & 4); }
bool usb_device_gadget_ums_is_active(void) { seen |= 8; return (busy & 8) != 0; }
bool usb_device_dma_is_quiesced(void) { seen |= 16; return !(busy & 16); }
int ram_disk_deinit(void) { assert(0); return 1; }
int sd_end_checked(void) { assert(0); return 1; }
int emmc_end_checked(void) { assert(0); return 1; }

static void reject(const struct exo_ld16_plan *input, const struct exo_ld16_mc_snapshot *mc,
                   const struct skr_r228_profile13_physical_span *active, size_t count,
                   enum exo_ld16_check why)
{
    struct exo_ld16_exclusions out, saved;
    memset(&out, 0xa5, sizeof out);
    memcpy(&saved, &out, sizeof out);
    assert(exo_ld16_check_geometry(input, mc, active, count, &out) == why);
    assert(!memcmp(&saved, &out, sizeof out));
}

static void check_bounds(void)
{
    struct exo_ld16_exclusions out;
    assert(exo_ld16_check_geometry(&plan, &empty, NULL, 0, &out) == EXO_LD16_MATCH);
    assert(out.dram_end == TOP && !out.active_count);
    assert(exo_ld16_check_geometry(&plan, &empty, NULL, 0, NULL) == EXO_LD16_CONTRACT);
    reject(NULL, &empty, NULL, 0, EXO_LD16_CONTRACT);
    reject(&plan, NULL, NULL, 0, EXO_LD16_CONTRACT);
    reject(&plan, &empty, NULL, 1, EXO_LD16_CONTRACT);
    struct exo_ld16_mc_snapshot mc = empty;
    mc.present ^= 1;
    reject(&plan, &mc, NULL, 0, EXO_LD16_UNCONFIRMED);

    struct exo_ld16_plan p = plan;
    p.initramfs.address = END;
    reject(&p, &empty, NULL, 0, EXO_LD16_RANGE);
    p.initramfs.address = 0xb5100000;
    reject(&p, &empty, NULL, 0, EXO_LD16_UNALIGNED);
    p.initramfs.address = 0xb5200000;
    reject(&p, &empty, NULL, 0, EXO_LD16_OVERLAP);
    p = plan;
    struct exo_ld16_bank bank = high;
    p.banks = &bank;
    bank.backing_physical = HIGH - SZ_2M;
    reject(&p, &empty, NULL, 0, EXO_LD16_RANGE);
    bank.backing_physical = UINT64_MAX - SZ_2M + 1;
    reject(&p, &empty, NULL, 0, EXO_LD16_RANGE);
    bank.backing_physical = TOP - bank.bytes;
    assert(exo_ld16_check_geometry(&p, &empty, NULL, 0, &out) == EXO_LD16_MATCH);
    bank.backing_physical += SZ_2M;
    reject(&p, &empty, NULL, 0, EXO_LD16_RANGE);
    mc = empty;
    mc.emem_cfg = 8192;
    bank.backing_physical = UINT64_C(0x200000000);
    assert(exo_ld16_check_geometry(&p, &mc, NULL, 0, &out) == EXO_LD16_MATCH);
    assert(out.dram_end == UINT64_C(0x280000000));
    bank.bytes -= SZ_2M;
    reject(&p, &mc, NULL, 0, EXO_LD16_CAPACITY);
}

static void check_collisions(void)
{
    struct exo_ld16_exclusions out;
    struct exo_ld16_mc_snapshot mc = empty;
    /* A 128 KiB GEN carveout at the last byte, and a 2 MiB SEC carveout
     * crossing 4 GiB from below. Even the latter overlaps the high bank. */
    mc.region[EXO_LD16_MC_GEN5] = (struct exo_ld16_mc_range){0x5ffe0000, 1, 1};
    reject(&plan, &mc, NULL, 0, EXO_LD16_ACTIVE);
    mc.region[EXO_LD16_MC_GEN5].base_lo = 0x60000000;
    mc.region[EXO_LD16_MC_SEC] = (struct exo_ld16_mc_range){0xfff00000, 0, 2};
    reject(&plan, &mc, NULL, 0, EXO_LD16_ACTIVE);
    mc.region[EXO_LD16_MC_SEC].size_units = 1;
    struct skr_r228_profile13_physical_span active[64];
    for (unsigned i = 0; i < 64; ++i)
        active[i] = (struct skr_r228_profile13_physical_span){ END + i, END + i + 1 };
    assert(exo_ld16_check_geometry(&plan, &mc, active, 62, &out) == EXO_LD16_MATCH);
    assert(out.active_count == 64 && out.active[0].end == HIGH);
    assert(out.active[1].begin == END && out.active[1].end == END + SZ_128K);
    assert(!memcmp(out.active + 2, active, sizeof *active * 62));
    reject(&plan, &mc, active, 63, EXO_LD16_UNCONFIRMED);
    reject(&plan, &mc, active, SIZE_MAX, EXO_LD16_UNCONFIRMED);
    active[61].end = active[61].begin;
    reject(&plan, &mc, active, 62, EXO_LD16_RANGE);
    /* The last byte of each full reservation, including unused slack. */
    static const uint64_t ends[] = {0xb0400000, 0xb0c00000, 0xb6000000, 0xb6200000, END};
    for (size_t i = 0; i < sizeof ends / sizeof *ends; ++i) {
        active[61] = (struct skr_r228_profile13_physical_span){ ends[i] - 1, ends[i] };
        reject(&plan, &mc, active, 62, EXO_LD16_ACTIVE);
    }
    assert(!seen);
}

static void check_platform(void)
{
    /* Even complete synthetic receipts cannot authorize an upper bank. */
    const struct exo_ld16_receipt receipts[] = {
        {0xb0200000, SZ_2M, 1}, {0xb0400000, SZ_8M, 1}, {0xb4000000, SZ_32M, 1},
        {0xb6000000, SZ_2M, 1}, {HIGH, EXO_LD16_MIN_RAM, 1}
    };
    struct exo_ld16_observation owner = {
        .generation = 17, .digest = {0x42}, .ram_disk_exclusive = 1,
        .storage_dma_quiesced = 1, .chainloader_inactive = 1,
        .owned = receipts, .owned_count = 5
    };
    assert(exo_ld16_preflight(&plan, &empty, NULL) == EXO_LD16_UNCONFIRMED);
    struct skr_r228_profile13_physical_span active = {END - 1, END};
    owner.active = &active;
    owner.active_count = 1;
    assert(exo_ld16_preflight(&plan, &empty, &owner) == EXO_LD16_ACTIVE);
    assert(!seen);
    active = (struct skr_r228_profile13_physical_span){END, TOP};
    exo_usb_gadget_session.owner = EXO_USB_PASSIVE;
    assert(exo_ld16_preflight(&plan, &empty, &owner) == EXO_LD16_UNCONFIRMED);
    exo_usb_gadget_session.owner = EXO_USB_NONE;
    exo_usb_gadget_session.phase = EXO_USB_STOPPING;
    assert(exo_ld16_preflight(&plan, &empty, &owner) == EXO_LD16_UNCONFIRMED);
    exo_usb_gadget_session.phase = EXO_USB_IDLE;
    uint32_t token = exo_usb_phy_reserve(&exo_usb_gadget_session, 1);
    assert(token && exo_usb_phy_held(&exo_usb_gadget_session, token));
    assert(exo_ld16_preflight(&plan, &empty, &owner) == EXO_LD16_UNCONFIRMED);
    assert(exo_usb_phy_release(&exo_usb_gadget_session, token, 1));
    /* An inconsistent snapshot must also fail without a reservation bit. */
    exo_usb_gadget_session.phy_quarantined = 1;
    assert(exo_ld16_preflight(&plan, &empty, &owner) == EXO_LD16_UNCONFIRMED);
    exo_usb_gadget_session = (struct exo_usb_session){0};
    chain_active = true;
    assert(exo_ld16_preflight(&plan, &empty, &owner) == EXO_LD16_UNCONFIRMED);
    chain_active = false;
    for (busy = 0; busy <= 16; busy = busy ? busy * 2 : 1) {
        seen = 0;
        assert(exo_ld16_preflight(&plan, &empty, &owner) ==
               (busy == 16 ? EXO_LD16_UNCONFIRMED : EXO_LD16_RANGE));
        assert(seen == (busy == 16 ? 16 : (16 | (busy ? 2 * busy - 1 : 31))));
        assert(owner.active == &active && owner.active_count == 1 && owner.storage_dma_quiesced == 1);
    }
}

int main(void)
{
    check_bounds();
    check_collisions();
    check_platform();
    puts("LD16 preflight: ABI2, MC and active exclusions, atomic failure, BDK, high bank denied");
    return 0;
}
