/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/remote/linux_direct14_assets.h"

static struct linux_direct14_asset_session begun(void)
{
    struct linux_direct14_asset_session s;
    linux_direct14_asset_session_init(&s);
    assert(linux_direct14_asset_session_begin(&s, 3, 1, 1,
        LINUX_DIRECT14_ASSET_CANONICAL_MISSING) ==
        LINUX_DIRECT14_ASSET_RESULT_OK);
    return s;
}

static int valid_next(uint32_t from, uint32_t to)
{
    return (from == LINUX_DIRECT14_ASSET_PHASE_WRITING &&
            to == LINUX_DIRECT14_ASSET_PHASE_SYNCED) ||
        (from == LINUX_DIRECT14_ASSET_PHASE_SYNCED &&
            to == LINUX_DIRECT14_ASSET_PHASE_CLOSED) ||
        (from == LINUX_DIRECT14_ASSET_PHASE_CLOSED &&
            to == LINUX_DIRECT14_ASSET_PHASE_VERIFIED) ||
        (from == LINUX_DIRECT14_ASSET_PHASE_VERIFIED &&
            to == LINUX_DIRECT14_ASSET_PHASE_RENAMED) ||
        (from == LINUX_DIRECT14_ASSET_PHASE_RENAMED &&
            to == LINUX_DIRECT14_ASSET_PHASE_REVERIFIED);
}

int main(void)
{
    static const uint32_t sizes[] = { 0x200000, 0x1088200, 0xd1 };
    static const uint32_t chunks[] = { 4444, 36727, 1 };
    for (uint32_t id = 1; id <= 3; ++id) {
        const struct linux_direct14_asset *a =
            linux_direct14_asset_by_id(id);
        assert(a && a->id == id && a->size == sizes[id - 1]);
        assert((a->size + LINUX_DIRECT14_ASSET_MAX_CHUNK - 1) /
            LINUX_DIRECT14_ASSET_MAX_CHUNK == chunks[id - 1]);
        assert(!strstr(a->path, "..") && !strstr(a->part_path, ".."));
        assert(a->path[0] != '/' && a->path[0] != '\\');
        assert(a->part_path[0] != '/' && a->part_path[0] != '\\');
        assert(strcmp(a->path, a->part_path) && a->sha256);
    }
    assert(!linux_direct14_asset_by_id(0));
    assert(!linux_direct14_asset_by_id(4));
    for (uint32_t good = 0; good <= 1; ++good)
        for (uint32_t trial = 0; trial <= 2; ++trial)
            for (uint32_t marker = 0xa0; marker <= 0xa1; ++marker) {
                const struct ab_state handoff = {.good = good, .trial = trial};
                assert(linux_direct14_asset_trial_allowed(&handoff, marker) ==
                    (good == 1 && trial == 0 && marker == 0xa0));
            }

    struct linux_direct14_asset_session s;
    linux_direct14_asset_session_init(&s);
    assert(linux_direct14_asset_session_safe_for_start(&s));
    /* A mount not owned by the stager is deliberately absent from the
     * cleanup predicate: an idle ABORT must not inspect or unmount it. */
    assert(!linux_direct14_asset_session_needs_cleanup(&s, 0, 0));
    assert(linux_direct14_asset_session_needs_cleanup(&s, 0, 1));
    assert(linux_direct14_asset_session_begin(&s, 0, 1, 1,
        LINUX_DIRECT14_ASSET_CANONICAL_MISSING) ==
        LINUX_DIRECT14_ASSET_RESULT_BAD_ARGUMENT);
    assert(linux_direct14_asset_session_begin(&s, 1, 0, 1,
        LINUX_DIRECT14_ASSET_CANONICAL_MISSING) ==
        LINUX_DIRECT14_ASSET_RESULT_NOT_TRIAL);
    assert(linux_direct14_asset_session_begin(&s, 1, 1, 0,
        LINUX_DIRECT14_ASSET_CANONICAL_MISSING) ==
        LINUX_DIRECT14_ASSET_RESULT_JOB_BUSY);
    assert(linux_direct14_asset_session_begin(&s, 1, 1, 1,
        LINUX_DIRECT14_ASSET_CANONICAL_READY) ==
        LINUX_DIRECT14_ASSET_RESULT_CANONICAL_READY);
    assert(linux_direct14_asset_session_safe_for_start(&s));
    assert(linux_direct14_asset_session_begin(&s, 1, 1, 1,
        LINUX_DIRECT14_ASSET_CANONICAL_MISMATCH) ==
        LINUX_DIRECT14_ASSET_RESULT_CANONICAL_MISMATCH);
    assert(linux_direct14_asset_session_safe_for_start(&s));

    s = begun();
    assert(linux_direct14_asset_chunk_allowed(&s, 3, 1, 1) ==
        LINUX_DIRECT14_ASSET_RESULT_WRONG_OFFSET);
    assert(linux_direct14_asset_chunk_allowed(&s, 2, 0, 1) ==
        LINUX_DIRECT14_ASSET_RESULT_WRONG_PHASE);
    assert(linux_direct14_asset_chunk_allowed(&s, 3, 0, 0) ==
        LINUX_DIRECT14_ASSET_RESULT_BAD_ARGUMENT);
    assert(linux_direct14_asset_chunk_allowed(&s, 3, 0, 473) ==
        LINUX_DIRECT14_ASSET_RESULT_BAD_ARGUMENT);
    assert(linux_direct14_asset_chunk_commit(&s, 3, 0, 200) ==
        LINUX_DIRECT14_ASSET_RESULT_OK);
    assert(linux_direct14_asset_chunk_commit(&s, 3, 200, 10) ==
        LINUX_DIRECT14_ASSET_RESULT_WRONG_SIZE);
    assert(linux_direct14_asset_chunk_commit(&s, 3, 200, 9) ==
        LINUX_DIRECT14_ASSET_RESULT_OK);

    for (uint32_t from = LINUX_DIRECT14_ASSET_PHASE_WRITING;
         from <= LINUX_DIRECT14_ASSET_PHASE_RENAMED; ++from)
        for (uint32_t to = LINUX_DIRECT14_ASSET_PHASE_IDLE;
             to <= LINUX_DIRECT14_ASSET_PHASE_UNCERTAIN; ++to) {
            struct linux_direct14_asset_session t = {
                from, 3, LINUX_DIRECT14_INITRAMFS_BYTES,
                LINUX_DIRECT14_INITRAMFS_BYTES
            };
            enum linux_direct14_asset_result r =
                linux_direct14_asset_advance(&t, from, to);
            assert((r == LINUX_DIRECT14_ASSET_RESULT_OK) ==
                valid_next(from, to));
            assert(t.phase == (valid_next(from, to) ? to : from));
        }

    s = begun();
    assert(linux_direct14_asset_advance(&s,
        LINUX_DIRECT14_ASSET_PHASE_WRITING,
        LINUX_DIRECT14_ASSET_PHASE_SYNCED) ==
        LINUX_DIRECT14_ASSET_RESULT_WRONG_SIZE);
    assert(linux_direct14_asset_chunk_commit(&s, 3, 0, 209) ==
        LINUX_DIRECT14_ASSET_RESULT_OK);
    const uint32_t p[] = { 1, 2, 3, 4, 5, 6 };
    for (size_t i = 0; i + 1 < sizeof p / sizeof p[0]; ++i)
        assert(linux_direct14_asset_advance(&s, p[i], p[i + 1]) ==
            LINUX_DIRECT14_ASSET_RESULT_OK);
    assert(linux_direct14_asset_session_publish(&s) ==
        LINUX_DIRECT14_ASSET_RESULT_OK);
    assert(linux_direct14_asset_session_safe_for_start(&s));

    s = begun();
    s.phase = LINUX_DIRECT14_ASSET_PHASE_RENAMED;
    assert(linux_direct14_asset_session_cancel_clean(&s) ==
        LINUX_DIRECT14_ASSET_RESULT_WRONG_PHASE);
    assert(linux_direct14_asset_session_publish(&s) ==
        LINUX_DIRECT14_ASSET_RESULT_WRONG_PHASE);
    s.phase = LINUX_DIRECT14_ASSET_PHASE_REVERIFIED;
    assert(linux_direct14_asset_session_cancel_clean(&s) ==
        LINUX_DIRECT14_ASSET_RESULT_WRONG_PHASE);

    s = begun();
    linux_direct14_asset_session_uncertain(&s);
    assert(linux_direct14_asset_wire_session_state(&s) == 2);
    assert(linux_direct14_asset_session_cancel_clean(&s) ==
        LINUX_DIRECT14_ASSET_RESULT_UNCERTAIN);
    puts("profile14 fixed asset transport state machine: PASS");
    return 0;
}
