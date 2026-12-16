/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>

#include "../exoboot/core/auto_iso_launch.h"

static struct exo_launch_decision launch(enum exo_boot_media_state disk,
                                         enum exo_boot_media_state iso)
{
    struct exo_launch_decision decision =
        exo_auto_iso_decide_launch(disk, iso);
    assert(exo_launch_decision_valid(&decision));
    return decision;
}

static struct exo_launch_decision choose(enum exo_boot_media_state disk,
                                         enum exo_boot_media_state iso,
                                         unsigned cancelled)
{
    struct exo_launch_decision decision =
        exo_auto_iso_decide_choice(disk, iso, cancelled);
    assert(exo_launch_decision_valid(&decision));
    return decision;
}

static void expect_no_effects(struct exo_launch_decision decision)
{
    assert(!decision.bootable_sources);
    assert(!decision.effects);
    assert(!decision.respect_boot_order);
}

int main(void)
{
    struct exo_launch_decision decision;

    for (enum exo_boot_media_state disk = EXO_BOOT_MEDIA_ABSENT;
         disk < EXO_BOOT_MEDIA_STATE_COUNT; ++disk) {
        for (enum exo_boot_media_state iso = EXO_BOOT_MEDIA_ABSENT;
             iso < EXO_BOOT_MEDIA_STATE_COUNT; ++iso) {
            decision = exo_auto_iso_decide_launch(disk, iso);
            assert(exo_launch_decision_valid(&decision));
            decision = exo_auto_iso_decide_choice(disk, iso, 0);
            assert(exo_launch_decision_valid(&decision));
            decision = exo_auto_iso_decide_choice(disk, iso, 1);
            assert(exo_launch_decision_valid(&decision));
        }
    }

    decision = launch(EXO_BOOT_MEDIA_ABSENT, EXO_BOOT_MEDIA_ABSENT);
    assert(decision.action == EXO_LAUNCH_OPEN_ISO_PICKER);
    assert(decision.reason == EXO_LAUNCH_REASON_NO_MEDIA);
    expect_no_effects(decision);

    decision = launch(EXO_BOOT_MEDIA_EMPTY, EXO_BOOT_MEDIA_ABSENT);
    assert(decision.action == EXO_LAUNCH_OPEN_ISO_PICKER);
    assert(decision.reason == EXO_LAUNCH_REASON_EMPTY_DISK);

    decision = launch(EXO_BOOT_MEDIA_NONBOOTABLE, EXO_BOOT_MEDIA_ABSENT);
    assert(decision.action == EXO_LAUNCH_OPEN_ISO_PICKER);
    assert(decision.reason == EXO_LAUNCH_REASON_DISK_NONBOOTABLE);

    decision = launch(EXO_BOOT_MEDIA_UNSUPPORTED, EXO_BOOT_MEDIA_ABSENT);
    assert(decision.action == EXO_LAUNCH_OPEN_ISO_PICKER);
    assert(decision.reason == EXO_LAUNCH_REASON_DISK_UNSUPPORTED);

    decision = launch(EXO_BOOT_MEDIA_ARCH_MISMATCH, EXO_BOOT_MEDIA_ABSENT);
    assert(decision.action == EXO_LAUNCH_OPEN_ISO_PICKER);
    assert(decision.reason == EXO_LAUNCH_REASON_DISK_ARCH_MISMATCH);

    decision = launch(EXO_BOOT_MEDIA_BOOTABLE_X64, EXO_BOOT_MEDIA_ABSENT);
    assert(decision.action == EXO_LAUNCH_BOOT_EXISTING);
    assert(decision.reason == EXO_LAUNCH_REASON_DISK_READY);
    assert(decision.bootable_sources == EXO_LAUNCH_SOURCE_DISK);
    assert(decision.effects == EXO_LAUNCH_EFFECT_START);
    assert(!decision.respect_boot_order);

    decision = launch(EXO_BOOT_MEDIA_EMPTY, EXO_BOOT_MEDIA_BOOTABLE_X64);
    assert(decision.action == EXO_LAUNCH_BOOT_EXISTING);
    assert(decision.reason == EXO_LAUNCH_REASON_ISO_READY);
    assert(decision.bootable_sources == EXO_LAUNCH_SOURCE_ISO);
    assert(decision.effects == EXO_LAUNCH_EFFECT_START);

    decision = launch(EXO_BOOT_MEDIA_BOOTABLE_X64,
                      EXO_BOOT_MEDIA_BOOTABLE_X64);
    assert(decision.action == EXO_LAUNCH_BOOT_EXISTING);
    assert(decision.reason == EXO_LAUNCH_REASON_DISK_AND_ISO_READY);
    assert(decision.bootable_sources ==
           (EXO_LAUNCH_SOURCE_DISK | EXO_LAUNCH_SOURCE_ISO));
    assert(decision.respect_boot_order);

    decision = launch(EXO_BOOT_MEDIA_BOOTABLE_X64,
                      EXO_BOOT_MEDIA_UNSUPPORTED);
    assert(decision.action == EXO_LAUNCH_BOOT_EXISTING);
    assert(decision.reason == EXO_LAUNCH_REASON_DISK_READY);
    assert(decision.bootable_sources == EXO_LAUNCH_SOURCE_DISK);

    decision = launch(EXO_BOOT_MEDIA_EMPTY, EXO_BOOT_MEDIA_NONBOOTABLE);
    assert(decision.action == EXO_LAUNCH_REPORT_MEDIA_ERROR);
    assert(decision.reason == EXO_LAUNCH_REASON_ISO_NONBOOTABLE);
    assert(decision.retry_picker && !decision.retry_launch);
    expect_no_effects(decision);

    decision = launch(EXO_BOOT_MEDIA_EMPTY, EXO_BOOT_MEDIA_UNSUPPORTED);
    assert(decision.reason == EXO_LAUNCH_REASON_ISO_UNSUPPORTED);
    assert(decision.retry_picker);

    decision = launch(EXO_BOOT_MEDIA_EMPTY, EXO_BOOT_MEDIA_ARCH_MISMATCH);
    assert(decision.reason == EXO_LAUNCH_REASON_ISO_ARCH_MISMATCH);
    assert(decision.retry_picker);

    decision = launch(EXO_BOOT_MEDIA_BOOTABLE_X64,
                      EXO_BOOT_MEDIA_READ_ERROR);
    assert(decision.action == EXO_LAUNCH_REPORT_MEDIA_ERROR);
    assert(decision.reason == EXO_LAUNCH_REASON_ISO_READ_ERROR);
    assert(decision.retry_picker && decision.retry_launch);

    decision = launch(EXO_BOOT_MEDIA_READ_ERROR,
                      EXO_BOOT_MEDIA_BOOTABLE_X64);
    assert(decision.action == EXO_LAUNCH_REPORT_MEDIA_ERROR);
    assert(decision.reason == EXO_LAUNCH_REASON_DISK_READ_ERROR);
    assert(!decision.retry_picker && decision.retry_launch);

    decision = choose(EXO_BOOT_MEDIA_EMPTY, EXO_BOOT_MEDIA_ABSENT, 1);
    assert(decision.action == EXO_LAUNCH_RETURN_TO_MACHINE);
    assert(decision.reason == EXO_LAUNCH_REASON_PICKER_CANCELLED);
    expect_no_effects(decision);

    decision = choose(EXO_BOOT_MEDIA_EMPTY,
                      EXO_BOOT_MEDIA_BOOTABLE_X64, 0);
    assert(decision.action == EXO_LAUNCH_ATTACH_ISO_AND_BOOT);
    assert(decision.bootable_sources == EXO_LAUNCH_SOURCE_ISO);
    assert(decision.effects ==
           (EXO_LAUNCH_EFFECT_ATTACH_ISO | EXO_LAUNCH_EFFECT_START));
    assert(!decision.respect_boot_order);

    decision = choose(EXO_BOOT_MEDIA_EMPTY, EXO_BOOT_MEDIA_ABSENT, 0);
    assert(decision.action == EXO_LAUNCH_REPORT_MEDIA_ERROR);
    assert(decision.reason == EXO_LAUNCH_REASON_ISO_MISSING);
    assert(decision.retry_picker && !decision.retry_launch);
    decision = choose(EXO_BOOT_MEDIA_EMPTY,
                      EXO_BOOT_MEDIA_READ_ERROR, 0);
    assert(decision.reason == EXO_LAUNCH_REASON_ISO_READ_ERROR);
    assert(decision.retry_picker && decision.retry_launch);

    decision = choose(EXO_BOOT_MEDIA_READ_ERROR,
                      EXO_BOOT_MEDIA_BOOTABLE_X64, 0);
    assert(decision.action == EXO_LAUNCH_REPORT_MEDIA_ERROR);
    assert(decision.reason == EXO_LAUNCH_REASON_DISK_READ_ERROR);
    assert(!decision.retry_picker && decision.retry_launch);

    decision = choose(EXO_BOOT_MEDIA_BOOTABLE_X64,
                      EXO_BOOT_MEDIA_BOOTABLE_X64, 0);
    assert(decision.action == EXO_LAUNCH_ATTACH_ISO_AND_BOOT);
    assert(decision.bootable_sources ==
           (EXO_LAUNCH_SOURCE_DISK | EXO_LAUNCH_SOURCE_ISO));
    assert(decision.respect_boot_order);

    for (enum exo_boot_media_state state = EXO_BOOT_MEDIA_ABSENT;
         state < EXO_BOOT_MEDIA_STATE_COUNT; ++state) {
        if (state == EXO_BOOT_MEDIA_BOOTABLE_X64)
            continue;
        decision = choose(EXO_BOOT_MEDIA_EMPTY, state, 0);
        assert(decision.action == EXO_LAUNCH_REPORT_MEDIA_ERROR);
        assert(decision.retry_picker);
        expect_no_effects(decision);
    }

    /* Installation repeat: a valid ISO choice starts without writes; once a
     * provider later observes a bootable disk and no ISO, Launch bypasses the
     * picker and starts the installed system from disk. */
    decision = choose(EXO_BOOT_MEDIA_EMPTY,
                      EXO_BOOT_MEDIA_BOOTABLE_X64, 0);
    assert(decision.action == EXO_LAUNCH_ATTACH_ISO_AND_BOOT);
    decision = launch(EXO_BOOT_MEDIA_BOOTABLE_X64, EXO_BOOT_MEDIA_ABSENT);
    assert(decision.action == EXO_LAUNCH_BOOT_EXISTING);
    assert(decision.bootable_sources == EXO_LAUNCH_SOURCE_DISK);

    decision = exo_auto_iso_decide_launch(
        (enum exo_boot_media_state)EXO_BOOT_MEDIA_STATE_COUNT,
        EXO_BOOT_MEDIA_ABSENT);
    assert(decision.action == EXO_LAUNCH_INVALID);
    assert(exo_launch_decision_valid(&decision));
    decision = exo_auto_iso_decide_choice(
        EXO_BOOT_MEDIA_EMPTY, EXO_BOOT_MEDIA_BOOTABLE_X64, 2);
    assert(decision.action == EXO_LAUNCH_INVALID);
    assert(exo_launch_decision_valid(&decision));

    decision = launch(EXO_BOOT_MEDIA_EMPTY, EXO_BOOT_MEDIA_ABSENT);
    decision.effects = EXO_LAUNCH_EFFECT_START;
    assert(!exo_launch_decision_valid(&decision));
    decision = launch(EXO_BOOT_MEDIA_BOOTABLE_X64,
                      EXO_BOOT_MEDIA_ABSENT);
    decision.reason = EXO_LAUNCH_REASON_ISO_READY;
    assert(!exo_launch_decision_valid(&decision));
    decision = launch(EXO_BOOT_MEDIA_EMPTY, EXO_BOOT_MEDIA_READ_ERROR);
    decision.retry_launch = 0;
    assert(!exo_launch_decision_valid(&decision));
    decision = choose(EXO_BOOT_MEDIA_EMPTY,
                      EXO_BOOT_MEDIA_BOOTABLE_X64, 0);
    decision.bootable_sources = EXO_LAUNCH_SOURCE_DISK;
    assert(!exo_launch_decision_valid(&decision));

    puts("Automatic ISO launch decision, cancellation and post-install repeat decision: PASS");
    return 0;
}
