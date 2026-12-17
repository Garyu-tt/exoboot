/* SPDX-License-Identifier: GPL-2.0-only */
#include "../bdk/usb/meapi_linux_direct16_release.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static struct exo_usb_session session;
static struct exo_ld16_release state;
static unsigned mask, before, after, f0, f1, pos, sequence;
static int hw_idle;
static uint8_t wire[36];

static int forbidden(void) { assert(0); return 1; }
static bool ram(void) { return !!(mask & 1); }
static bool sd(void) { return !(mask & 2); }
static bool emmc(void) { return !(mask & 4); }
static bool ums(void) { return !!(mask & 8); }
static bool usb(void) { return !(mask & 16) && session.phase == EXO_USB_IDLE; }
static const struct skr_r228_profile13_platform_ownership_ops ops = {
    forbidden, ram, forbidden, sd, forbidden, emmc, ums, usb
};

static void end(void *ctx)
{
    assert(ctx == &session && session.phase == EXO_USB_STOPPING && !sequence);
    sequence = 1;
}

static int readback(void *ctx)
{
    assert(ctx == &session && session.phase == EXO_USB_STOPPING && sequence == 1);
    sequence = 2;
    return hw_idle;
}

static uint32_t flags(void)
{
    assert(sequence == 2 && (pos == 0 || pos == 3));
    return exo_ld16_release_flags(&session, 1) ^ (pos++ == 0 ? f0 : f1);
}

static uint32_t busy(void)
{
    assert(sequence == 2 && (pos == 1 || pos == 2));
    return exo_ld16_busy_flags(&ops) ^ (pos++ == 1 ? before : after);
}

static void absent(void)
{
    memset(wire, 0x5a, sizeof wire);
    assert(!exo_ld16_release_reply(&state, 2, wire, sizeof wire));
    for (size_t i = 0; i < sizeof wire; ++i) assert(wire[i] == 0x5a);
}

static void stop(int running, int success)
{
    const struct exo_usb_teardown_ops teardown = { end, readback };
    assert(exo_usb_acquire(&session, EXO_USB_PASSIVE));
    exo_ld16_release_begin(&state);
    if (running) assert(exo_usb_running(&session, EXO_USB_PASSIVE));
    pos = sequence = 0;
    hw_idle = success;
    const int ok = exo_usb_stop_teardown_release(&session, EXO_USB_PASSIVE, &teardown, &session);
    assert(ok == success && sequence == 2);
    exo_ld16_release_record(&state, running, ok, UINT32_MAX, busy, flags);
    assert(pos == ((success && running) ? 4u : 0u));
    assert(session.phase == (success ? EXO_USB_IDLE : EXO_USB_STOPPING));
    absent(); /* Even a good record cannot be read in its own session. */
}

int main(int argc, char **argv)
{
    absent();
    assert(exo_ld16_busy_flags(NULL) == UINT32_MAX);
    for (mask = 0; mask <= 31; ++mask) {
        assert(exo_ld16_busy_flags(&ops) == mask);
        assert(skr_r228_profile13_platform_storage_is_quiesced_with_ops(&ops) == !mask);
    }
    mask = 2; /* Mounted SD remains busy after a successful USB retirement. */
    stop(1, 1);
    exo_ld16_release_begin(&state);
    assert(!exo_ld16_release_reply(&state, 1, wire, sizeof wire));
    assert(!exo_ld16_release_reply(&state, 2, wire, sizeof wire - 1));
    assert(!exo_ld16_release_reply(&state, 2, NULL, sizeof wire));
    assert(exo_ld16_release_reply(&state, 2, wire, sizeof wire) == sizeof wire);
    const uint32_t expected[] = {3,2,2,1,UINT32_MAX,2,2,7,7};
    for (unsigned i = 0; i < 9; ++i) assert(exo_cmd_get(wire + i * 4) == expected[i]);
    if (argc == 2 && !strcmp(argv[1], "--emit"))
        return fwrite(wire, 1, sizeof wire, stdout) != sizeof wire;
    exo_ld16_release_begin(&state);
    absent(); /* No cached reply after a skipped session. */
    stop(0, 1);
    exo_ld16_release_begin(&state);
    absent();
    for (unsigned i = 0; i < 32; ++i) {
        after = UINT32_C(1) << i;
        stop(1, 1);
        assert(!state.released);
        after = 0;
        f1 = UINT32_C(1) << i;
        stop(1, 1);
        assert(!state.released);
        f1 = 0;
    }
    before = after = 32;
    stop(1, 1);
    assert(!state.released);
    before = after = 0;
    f0 = f1 = 8;
    stop(1, 1);
    assert(!state.released);
    f0 = f1 = 0;
    stop(1, 1);
    assert(state.released);
    stop(1, 0);
    assert(!state.released && session.owner == EXO_USB_PASSIVE);
    state.current = state.released = UINT32_MAX;
    exo_ld16_release_begin(&state);
    assert(state.current == UINT32_MAX && !state.released);
    absent();
    puts("LD16 USB release: teardown/readback, Profile13 parity, no stale, failed or torn sample");
    return 0;
}
